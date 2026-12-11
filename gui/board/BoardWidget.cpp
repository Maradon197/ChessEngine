#include "BoardWidget.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <numbers>

#include <QAction>
#include <QCursor>
#include <QFont>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPainterPathStroker>
#include <QVariantAnimation>

#include "MoveBits.hpp"

#include "Doorman.hpp"

using namespace moveBits;

namespace {

const QColor DRAG_HOVER_COLOR(255, 255, 255, 80);
const QColor WHITE_PIECE_FILL(250, 250, 250);
const QColor WHITE_PIECE_DETAIL(25, 25, 25);
const QColor BLACK_PIECE_FILL(35, 35, 35);
const QColor BLACK_PIECE_OUTLINE(10, 10, 10);

constexpr qreal PIECE_SCALE = 0.84;	//king height relative to square size
constexpr qreal FADED_PIECE_OPACITY = 0.35;	//engine annotation: a piece that is gone once the expected exchange is over
constexpr int GHOST_FILL_ALPHA = 70;	//engine annotation: a piece that will stand here then, in the engine arrow color
constexpr int GHOST_OUTLINE_ALPHA = 200;
constexpr qreal MOVED_AWAY_OPACITY = 0.08;	//right-drag as a ghost: the original stays barely visible where it left
constexpr qreal USER_GHOST_OPACITY = 0.55;	//the moved piece, see-through, outlined in the ghost color
constexpr qreal USER_GHOST_PREVIEW_OPACITY = 0.35;	//while the right button is still down
constexpr qreal MATERIAL_STRIP = 0.42;	//height of the captured-pieces strips above and below the board, in squares
constexpr qreal MATERIAL_ICON = 0.58;	//captured piece height in the strip
constexpr std::array<int, 6> START_COUNTS = {8, 2, 2, 2, 1, 1};
constexpr std::array<int, 6> MATERIAL_VALUES = {1, 3, 3, 5, 9, 0};
//board control tint: the field is laid over the squares in overlay mode, mid grey leaves a square as it is, white
//lightens it, black darkens it; how far it goes is the user's tint strength (sidebar slider)
constexpr int CONTROL_FADE_DURATION = 500;
constexpr int FLASH_ALPHA = 200;	//the flash outline at its strongest, in the engine arrow colour
constexpr qreal FLASH_WIDTH = 0.07;	//of a square

//the two fields mixed per pixel, both the same size and format
QImage mixFields(const QImage& from, const QImage& to, qreal progress) {
	if (from.isNull() || from.size() != to.size() || from.format() != to.format()) {
		return to;
	}
	QImage mixed(to.size(), to.format());
	const int weight = static_cast<int>(std::lround(std::clamp(progress, 0.0, 1.0) * 256));
	for (int y = 0; y < to.height(); ++y) {
		const uchar* a = from.constScanLine(y);
		const uchar* b = to.constScanLine(y);
		uchar* out = mixed.scanLine(y);
		for (qsizetype x = 0; x < to.bytesPerLine(); ++x) {
			out[x] = static_cast<uchar>((a[x] * (256 - weight) + b[x] * weight) >> 8);
		}
	}
	return mixed;
}

struct PieceShapes {
	std::array<QPainterPath, 6> solid;
	std::array<QPainterPath, 6> detail;	//outline glyph, drawn over white pieces
};

//placeholder pieces from unicode glyphs, normalized so the king is 1.0 high
const PieceShapes& getPieceShapes() {
	static const PieceShapes shapes = [] {
		const std::array<char16_t, 6> solidGlyphs = {u'♟', u'♞', u'♝', u'♜', u'♛', u'♚'};
		const std::array<char16_t, 6> detailGlyphs = {u'♙', u'♘', u'♗', u'♖', u'♕', u'♔'};
		const std::array<char, 6> fallbackLetters = {'P', 'N', 'B', 'R', 'Q', 'K'};

		QFont font;
		font.setFamilies({"Segoe UI Symbol", "DejaVu Sans", "Noto Sans Symbols2", "FreeSerif"});
		font.setPixelSize(100);

		PieceShapes raw;
		for (int type = 0; type < 6; ++type) {
			raw.solid[type].addText(0, 0, font, QString(QChar(solidGlyphs[type])));
			raw.detail[type].addText(0, 0, font, QString(QChar(detailGlyphs[type])));
			if (raw.solid[type].isEmpty()) {
				raw.solid[type].addText(0, 0, font, QString(QChar(fallbackLetters[type])));
				raw.detail[type] = QPainterPath();
			}
		}

		const qreal reference = std::max<qreal>(1.0, raw.solid[KING].boundingRect().height());
		PieceShapes normalized;
		for (int type = 0; type < 6; ++type) {
			const QPointF center = raw.solid[type].boundingRect().center();
			QTransform transform;
			transform.scale(1.0 / reference, 1.0 / reference);
			transform.translate(-center.x(), -center.y());
			normalized.solid[type] = transform.map(raw.solid[type]);
			normalized.detail[type] = transform.map(raw.detail[type]);
		}
		return normalized;
	}();
	return shapes;
}

QString getPieceName(PieceType type) {
	switch (type) {
		case KNIGHT: return QObject::tr("Knight");
		case BISHOP: return QObject::tr("Bishop");
		case ROOK: return QObject::tr("Rook");
		case QUEEN: return QObject::tr("Queen");
		case KING: return QObject::tr("King");
		case PAWN: return QObject::tr("Pawn");
		default: return QObject::tr("Piece");
	}
}

} // !namespace

BoardWidget::BoardWidget(Doorman& doorman, QWidget* parent)
	: QWidget(parent) {
	setMinimumSize(320, 320);
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	position.ep_square = NO_SQUARE;

	flash = new QVariantAnimation(this);
	flash->setStartValue(0.0);
	flash->setEndValue(1.0);
	connect(flash, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
		flashLevel = std::sin(value.toReal() * std::numbers::pi);	//up and down again
		update();
	});
	connect(flash, &QVariantAnimation::finished, this, [this] {
		flashLevel = 0;
		flashedSquare = NO_SQUARE;
		update();
	});

	controlFade = new QVariantAnimation(this);
	controlFade->setStartValue(0.0);
	controlFade->setEndValue(1.0);
	controlFade->setDuration(CONTROL_FADE_DURATION);
	controlFade->setEasingCurve(QEasingCurve::InOutQuad);
	connect(controlFade, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
		controlFadeProgress = value.toReal();
		update();
	});
	doorman.attach(*this);
}

void BoardWidget::setPosition(const Position& newPosition) {
	position = newPosition;
	legalMoves.count = 0;
	endInteraction(false);
	update();
}

const Position& BoardWidget::getPosition() const {
	return position;
}

//visual only, the position from setPosition() is authoritative
void BoardWidget::playMove(Move move) {
	const Square source = getSource(move);
	const Square destination = getDestination(move);
	Color color;
	PieceType type;

	if (getPieceAt(source, color, type)) {
		const Bitboard destinationBit = getSquareBit(destination);
		for (auto& colorPieces : position.pieces) {
			for (Bitboard& bitboard : colorPieces) {
				bitboard &= ~destinationBit;
			}
		}
		position.pieces[color][type] &= ~getSquareBit(source);

		if (isCastle(move)) {	//works for king to g/c-file and king takes rook
			const int rank = getRank(source);
			const bool kingside = getFile(destination) > getFile(source);
			position.pieces[color][ROOK] &= ~getSquareBit(makeSquare(kingside ? 7 : 0, rank));
			position.pieces[color][ROOK] |= getSquareBit(makeSquare(kingside ? 5 : 3, rank));
			position.pieces[color][KING] |= getSquareBit(makeSquare(kingside ? 6 : 2, rank));
		} else if (isPromotion(move) && getPromotionType(move) > PAWN && getPromotionType(move) < KING) {
			position.pieces[color][getPromotionType(move)] |= destinationBit;
		} else {
			position.pieces[color][type] |= destinationBit;
		}

		if (isEnPassant(move)) {
			const Square capturedSquare = color == WHITE ? destination - 8 : destination + 8;
			position.pieces[!color][PAWN] &= ~getSquareBit(capturedSquare);
		}

		position.color_occupancy[WHITE] = 0;
		position.color_occupancy[BLACK] = 0;
		for (int pieceType = 0; pieceType < 6; ++pieceType) {
			position.color_occupancy[WHITE] |= position.pieces[WHITE][pieceType];
			position.color_occupancy[BLACK] |= position.pieces[BLACK][pieceType];
		}
		position.total_occupancy = position.color_occupancy[WHITE] | position.color_occupancy[BLACK];
		position.side_to_move = !color;
		position.ep_square = NO_SQUARE;
	}

	lastMove = move;
	legalMoves.count = 0;
	endInteraction(false);
	update();
}

void BoardWidget::setLegalMoves(const MoveList& newLegalMoves) {
	legalMoves = newLegalMoves;
	update();
}

void BoardWidget::clearLegalMoves() {
	legalMoves.count = 0;
	update();
}

void BoardWidget::setLastMove(Move move) {
	lastMove = move;
	update();
}

void BoardWidget::clearLastMove() {
	lastMove.reset();
	update();
}

void BoardWidget::setOrientation(Color bottomColor) {
	orientation = bottomColor;
	update();
}

Color BoardWidget::getOrientation() const {
	return orientation;
}

void BoardWidget::setInteractive(bool newInteractive) {
	interactive = newInteractive;
	if (!interactive && !isPremoving()) {
		endInteraction(false);
	}
}

bool BoardWidget::isInteractive() const {
	return interactive;
}

void BoardWidget::setUserHighlights(const std::vector<Highlight>& highlights) {
	userHighlights = highlights;
	update();
}

void BoardWidget::setUserArrows(const std::vector<Arrow>& arrows) {
	userArrows = arrows;
	update();
}

void BoardWidget::clearUserAnnotations() {
	userHighlights.clear();
	userArrows.clear();
	userGhostMoves.clear();
	update();
}

const std::vector<Highlight>& BoardWidget::getUserHighlights() const {
	return userHighlights;
}

std::vector<Arrow> BoardWidget::getUserArrows() const {
	std::vector<Arrow> arrows = userArrows;
	arrows.insert(arrows.end(), userGhostMoves.begin(), userGhostMoves.end());
	return arrows;
}

void BoardWidget::setEngineHighlights(const std::vector<Highlight>& highlights) {
	engineHighlights = highlights;
	update();
}

void BoardWidget::setEngineArrows(const std::vector<Arrow>& arrows) {
	engineArrows = arrows;
	update();
}

void BoardWidget::setEngineGhosts(const std::vector<GhostPiece>& ghosts, const std::vector<Square>& faded) {
	engineGhosts = ghosts;
	fadedSquares = 0;
	for (Square square : faded) {
		if (isValidSquare(square)) fadedSquares |= getSquareBit(square);
	}
	update();
}

void BoardWidget::clearEngineAnnotations() {
	engineHighlights.clear();
	engineArrows.clear();
	engineGhosts.clear();
	fadedSquares = 0;
	update();
}

void BoardWidget::setPremoveSide(std::optional<Color> side) {
	if (premoveSide != side) {
		premove.reset();
		if (isPremoving()) {
			endInteraction(false);
		}
	}
	premoveSide = side;
	update();
}

std::optional<Arrow> BoardWidget::takePremove() {
	const std::optional<Arrow> taken = premove;
	premove.reset();
	update();
	return taken;
}

void BoardWidget::playPremove(Arrow move) {
	if (isPremoving() || !interactive) {
		return;	//still not this side's turn, or the game is over
	}
	endInteraction(false);
	attemptMove(move.getSource(), move.getDestination());
}

void BoardWidget::flashSquare(Square square, int durationMs) {
	flash->stop();
	flashedSquare = square;
	flashLevel = 0;
	if (!isValidSquare(square) || durationMs <= 0) {
		flashedSquare = NO_SQUARE;
		update();
		return;
	}
	flash->setDuration(durationMs);
	flash->start();
}

void BoardWidget::setControlTintStrength(qreal strength) {
	controlTintStrength = std::clamp(strength, 0.0, 1.0);
	update();
}

void BoardWidget::setControlField(const QImage& field) {
	//whatever is on screen right now fades out
	previousControlField = controlFade->state() == QAbstractAnimation::Running
		? mixFields(previousControlField, controlField, controlFadeProgress) : controlField;
	if (previousControlField.isNull() && !field.isNull()) {
		previousControlField = QImage(field.size(), field.format());	//from no tint: from mid grey
		previousControlField.fill(128);
	} else if (field.isNull() && !previousControlField.isNull()) {
		controlFade->stop();
		controlField = QImage();
		previousControlField = QImage();
		update();
		return;
	}
	controlField = field.convertToFormat(QImage::Format_Grayscale8);
	controlFade->stop();
	controlFadeProgress = 0;
	controlFade->start();
	update();
}

void BoardWidget::setColor(ColorRole role, const QColor& color) {
	const auto index = static_cast<std::size_t>(role);
	if (index < COLOR_ROLE_COUNT) {
		colors[index] = color;
		update();
	}
}

const QColor& BoardWidget::getColor(ColorRole role) const {
	return colors[static_cast<std::size_t>(role)];
}

QSize BoardWidget::sizeHint() const {
	return {640, 640};
}

//leaves room above and below for the captured pieces
int BoardWidget::getSquareSize() const {
	return std::max(1, std::min(width() / 8, static_cast<int>(height() / (8 + 2 * MATERIAL_STRIP))));
}

qreal BoardWidget::getMaterialStripHeight() const {
	return getSquareSize() * MATERIAL_STRIP;
}

QRect BoardWidget::getBoardRect() const {
	const int boardSize = getSquareSize() * 8;
	return {(width() - boardSize) / 2, (height() - boardSize) / 2, boardSize, boardSize};
}

QRectF BoardWidget::getSquareRect(Square square) const {
	const int column = orientation == WHITE ? getFile(square) : 7 - getFile(square);
	const int row = orientation == WHITE ? 7 - getRank(square) : getRank(square);
	const QRect board = getBoardRect();
	const int size = getSquareSize();
	return QRectF(board.left() + column * size, board.top() + row * size, size, size);
}

QPointF BoardWidget::getSquareCenter(Square square) const {
	return getSquareRect(square).center();
}

Square BoardWidget::getSquareAt(const QPointF& point) const {
	const QRect board = getBoardRect();
	if (point.x() < board.left() || point.y() < board.top()
		|| point.x() >= board.left() + board.width() || point.y() >= board.top() + board.height()) {
		return NO_SQUARE;
	}
	const int size = getSquareSize();
	const int column = std::clamp(static_cast<int>((point.x() - board.left()) / size), 0, 7);
	const int row = std::clamp(static_cast<int>((point.y() - board.top()) / size), 0, 7);
	const int file = orientation == WHITE ? column : 7 - column;
	const int rank = orientation == WHITE ? 7 - row : row;
	return makeSquare(file, rank);
}

bool BoardWidget::getPieceAt(Square square, Color& color, PieceType& type) const {
	if (!isValidSquare(square)) {
		return false;
	}
	const Bitboard bit = getSquareBit(square);
	for (int pieceColor = 0; pieceColor < 2; ++pieceColor) {
		for (int pieceType = 0; pieceType < 6; ++pieceType) {
			if (position.pieces[pieceColor][pieceType] & bit) {
				color = static_cast<Color>(pieceColor);
				type = static_cast<PieceType>(pieceType);
				return true;
			}
		}
	}
	return false;
}

std::vector<Move> BoardWidget::getLegalMovesFrom(Square source) const {
	std::vector<Move> moves;
	const std::size_t count = std::min(legalMoves.count, MAX_MOVES);
	for (std::size_t index = 0; index < count; ++index) {
		if (getSource(legalMoves.moves[index]) == source) {
			moves.push_back(legalMoves.moves[index]);
		}
	}
	return moves;
}

std::vector<Move> BoardWidget::getLegalMovesBetween(Square source, Square destination) const {
	std::vector<Move> moves = getLegalMovesFrom(source);
	std::erase_if(moves, [destination](Move move) { return getDestination(move) != destination; });
	return moves;
}

void BoardWidget::paintEvent(QPaintEvent* event) {
	Q_UNUSED(event);
	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing);
	const UserGhostLayout ghostLayout = getUserGhostLayout();

	paintBoard(painter);
	paintControlTint(painter);
	paintCoordinates(painter);
	paintSelections(painter);
	paintPieces(painter, ghostLayout.faded, ghostLayout.hidden);
	paintGhosts(painter, ghostLayout);
	paintLegalMoves(painter);
	paintFlash(painter);
	paintArrows(painter, ghostLayout);
	paintDraggedPiece(painter);
	paintMaterial(painter);
}

//plays the user's arrows on a copy of the board, in the order they were drawn, so a piece can be moved on and on
BoardWidget::UserGhostLayout BoardWidget::getUserGhostLayout() const {
	UserGhostLayout layout;
	const bool previewing = isValidSquare(annotationStartSquare) && isValidSquare(annotationCurrentSquare)
		&& annotationStartSquare != annotationCurrentSquare;
	layout.arrows = userArrows;

	struct Occupant {
		bool present = false;
		Color color = WHITE;
		PieceType type = PAWN;
	};
	std::array<Occupant, 64> squares{};
	std::array<int, 64> ghostAt{};
	ghostAt.fill(-1);
	for (Square square = 0; square < 64; ++square) {
		Occupant& occupant = squares[square];
		occupant.present = getPieceAt(square, occupant.color, occupant.type);
	}

	//false: nothing stands on source, the arrow stays an arrow
	const auto play = [&](Square source, Square destination, bool preview) {
		if (!squares[source].present) {
			return false;
		}
		if (ghostAt[source] >= 0) {	//a ghost moves on
			layout.ghosts[static_cast<std::size_t>(ghostAt[source])].square = NO_SQUARE;
			ghostAt[source] = -1;
		} else {	//the real piece leaves
			layout.faded |= getSquareBit(source);
		}
		if (ghostAt[destination] >= 0) {	//takes a ghost
			layout.ghosts[static_cast<std::size_t>(ghostAt[destination])].square = NO_SQUARE;
		} else if (squares[destination].present) {	//takes a real piece: gone from view, back with the next left click
			layout.hidden |= getSquareBit(destination);
		}
		Occupant moved = squares[source];
		if (moved.type == PAWN && (getRank(destination) == 0 || getRank(destination) == 7)) {
			moved.type = QUEEN;
		}
		layout.ghosts.push_back({destination, moved.color, moved.type, preview});
		ghostAt[destination] = static_cast<int>(layout.ghosts.size()) - 1;
		squares[destination] = moved;
		squares[source] = {};
		return true;
	};

	for (const Arrow& arrow : userGhostMoves) {
		if (!play(arrow.getSource(), arrow.getDestination(), false)) {
			layout.arrows.push_back(arrow);
		}
	}
	//the drag in progress, unless it lands on an existing one of its kind: letting go there removes it
	const Arrow preview(annotationStartSquare, annotationCurrentSquare);
	const std::vector<Arrow>& sameKind = annotationGhost ? userGhostMoves : userArrows;
	if (previewing && std::find(sameKind.begin(), sameKind.end(), preview) == sameKind.end()) {
		layout.previewIsArrow = !annotationGhost || !play(annotationStartSquare, annotationCurrentSquare, true);
	}
	return layout;
}

void BoardWidget::paintBoard(QPainter& painter) const {
	for (Square square = 0; square < 64; ++square) {
		const bool isLight = (getFile(square) + getRank(square)) % 2 == 1;
		painter.fillRect(getSquareRect(square), isLight ? getColor(ColorRole::LIGHT_SQUARE) : getColor(ColorRole::DARK_SQUARE));
	}
}

void BoardWidget::paintControlTint(QPainter& painter) const {
	if (controlField.isNull()) {
		return;
	}
	QImage shown = controlFadeProgress < 1 ? mixFields(previousControlField, controlField, controlFadeProgress) : controlField;
	if (orientation == BLACK) {
		shown = shown.mirrored(true, true);	//rank 1 at the top, the h-file on the left
	}
	painter.save();
	painter.setRenderHint(QPainter::SmoothPixmapTransform);
	painter.setCompositionMode(QPainter::CompositionMode_Overlay);
	painter.setOpacity(controlTintStrength);
	painter.drawImage(QRectF(getBoardRect()), shown);
	painter.restore();
}

void BoardWidget::paintCoordinates(QPainter& painter) const {
	const int size = getSquareSize();
	const qreal padding = std::max(2, size / 24);
	QFont font = painter.font();
	font.setPixelSize(std::max(8, size / 6));
	font.setBold(true);
	painter.setFont(font);

	const int bottomRank = orientation == WHITE ? 0 : 7;
	const int leftFile = orientation == WHITE ? 0 : 7;
	for (int index = 0; index < 8; ++index) {
		const Square fileSquare = makeSquare(index, bottomRank);
		painter.setPen((index + bottomRank) % 2 == 1 ? getColor(ColorRole::DARK_SQUARE) : getColor(ColorRole::LIGHT_SQUARE));
		painter.drawText(getSquareRect(fileSquare).adjusted(padding, padding, -padding, -padding),
			Qt::AlignRight | Qt::AlignBottom, QString(QChar('a' + index)));

		const Square rankSquare = makeSquare(leftFile, index);
		painter.setPen((leftFile + index) % 2 == 1 ? getColor(ColorRole::DARK_SQUARE) : getColor(ColorRole::LIGHT_SQUARE));
		painter.drawText(getSquareRect(rankSquare).adjusted(padding, padding, -padding, -padding),
			Qt::AlignLeft | Qt::AlignTop, QString(QChar('1' + index)));
	}
}

void BoardWidget::paintSelections(QPainter& painter) const {
	if (lastMove) {
		painter.fillRect(getSquareRect(getSource(*lastMove)), getColor(ColorRole::LAST_MOVE));
		painter.fillRect(getSquareRect(getDestination(*lastMove)), getColor(ColorRole::LAST_MOVE));
	}
	if (premove) {
		painter.fillRect(getSquareRect(premove->getSource()), getColor(ColorRole::PREMOVE));
		painter.fillRect(getSquareRect(premove->getDestination()), getColor(ColorRole::PREMOVE));
	}
	if (inputState != InputState::IDLE && isValidSquare(selectedSquare)) {
		painter.fillRect(getSquareRect(selectedSquare), getColor(ColorRole::SELECTION));
	}
	if (inputState == InputState::DRAGGING) {
		const Square hoverSquare = getSquareAt(dragCursor);
		if (isValidSquare(hoverSquare) && hoverSquare != selectedSquare) {
			painter.fillRect(getSquareRect(hoverSquare), DRAG_HOVER_COLOR);
		}
	}
	for (const Highlight& highlight : engineHighlights) {
		if (isValidSquare(highlight.toSquare())) {
			painter.fillRect(getSquareRect(highlight.toSquare()), getColor(ColorRole::ENGINE_HIGHLIGHT));
		}
	}
	for (const Highlight& highlight : userHighlights) {
		if (isValidSquare(highlight.toSquare())) {
			painter.fillRect(getSquareRect(highlight.toSquare()), getColor(ColorRole::USER_HIGHLIGHT));
		}
	}
}

void BoardWidget::paintPieces(QPainter& painter, Bitboard movedAway, Bitboard hidden) const {
	for (Square square = 0; square < 64; ++square) {
		Color color;
		PieceType type;
		if (!getPieceAt(square, color, type)) {
			continue;
		}
		if (inputState == InputState::DRAGGING && square == selectedSquare) {
			continue;
		}
		const Bitboard bit = getSquareBit(square);
		if (hidden & bit) {
			continue;
		}
		painter.setOpacity((movedAway & bit) ? MOVED_AWAY_OPACITY : (fadedSquares & bit) ? FADED_PIECE_OPACITY : 1.0);
		paintPiece(painter, color, type, getSquareCenter(square));
	}
	painter.setOpacity(1.0);
}

//engine: in the engine's color, see-through, where pieces will stand once the exchange the engine expects is over
//user (right-drags as ghosts): the moved piece itself, see-through, with an outline in the user's arrow color
void BoardWidget::paintGhosts(QPainter& painter, const UserGhostLayout& layout) const {
	const PieceShapes& shapes = getPieceShapes();
	const qreal scale = getSquareSize() * PIECE_SCALE;
	QColor fill = getColor(ColorRole::ENGINE_ARROW);
	fill.setAlpha(GHOST_FILL_ALPHA);
	QColor outline = getColor(ColorRole::ENGINE_ARROW);
	outline.setAlpha(GHOST_OUTLINE_ALPHA);
	for (const GhostPiece& ghost : engineGhosts) {
		if (!isValidSquare(ghost.square) || ghost.type < PAWN || ghost.type > KING) continue;
		const QPointF center = getSquareCenter(ghost.square);
		QTransform transform;
		transform.translate(center.x(), center.y());
		transform.scale(scale, scale);
		const QPainterPath solid = transform.map(shapes.solid[ghost.type]);
		painter.fillPath(solid, fill);
		painter.strokePath(solid, QPen(outline, std::max(1.0, scale * 0.015)));
		const QPainterPath detail = transform.map(shapes.detail[ghost.type]);
		if (!detail.isEmpty()) {
			painter.fillPath(detail, outline);
		}
	}

	QColor userOutline = getColor(ColorRole::USER_GHOST);
	userOutline.setAlpha(GHOST_OUTLINE_ALPHA);
	for (const UserGhost& ghost : layout.ghosts) {
		if (!isValidSquare(ghost.square) || ghost.type < PAWN || ghost.type > KING) continue;
		const qreal opacity = ghost.preview ? USER_GHOST_PREVIEW_OPACITY : USER_GHOST_OPACITY;
		const QPointF center = getSquareCenter(ghost.square);
		painter.setOpacity(opacity);
		paintPiece(painter, ghost.color, ghost.type, center);
		QTransform transform;
		transform.translate(center.x(), center.y());
		transform.scale(scale, scale);
		const QPainterPath solid = transform.map(shapes.solid[ghost.type]);
		QColor tint = userOutline;
		tint.setAlpha(GHOST_FILL_ALPHA);
		painter.fillPath(solid, tint);
		painter.setOpacity(std::min(1.0, opacity * 1.6));
		painter.strokePath(solid, QPen(userOutline, std::max(1.5, scale * 0.03)));
	}
	painter.setOpacity(1.0);
}

void BoardWidget::paintLegalMoves(QPainter& painter) const {
	if (inputState == InputState::IDLE || !isValidSquare(selectedSquare)) {
		return;
	}
	const qreal size = getSquareSize();
	Bitboard paintedSquares = 0;	//promotions repeat destinations

	painter.save();
	painter.setPen(Qt::NoPen);
	painter.setBrush(getColor(ColorRole::LEGAL_MOVE));
	for (Move move : getLegalMovesFrom(selectedSquare)) {
		const Square destination = getDestination(move);
		if (paintedSquares & getSquareBit(destination)) {
			continue;
		}
		paintedSquares |= getSquareBit(destination);

		const QPointF center = getSquareCenter(destination);
		Color color;
		PieceType type;
		if (getPieceAt(destination, color, type)) {
			QPainterPath ring;
			ring.addEllipse(center, size * 0.5, size * 0.5);
			ring.addEllipse(center, size * 0.41, size * 0.41);
			ring.setFillRule(Qt::OddEvenFill);
			painter.drawPath(ring);
		} else {
			painter.drawEllipse(center, size * 0.16, size * 0.16);
		}
	}
	painter.restore();
}

void BoardWidget::paintArrows(QPainter& painter, const UserGhostLayout& layout) const {
	for (const Arrow& arrow : engineArrows) {
		paintArrow(painter, arrow.getSource(), arrow.getDestination(), getColor(ColorRole::ENGINE_ARROW));
	}
	for (const Arrow& arrow : layout.arrows) {	//all of them, or with ghosts the ones that move no piece
		paintArrow(painter, arrow.getSource(), arrow.getDestination(), getColor(ColorRole::USER_ARROW));
	}
	if (layout.previewIsArrow) {
		QColor previewColor = getColor(ColorRole::USER_ARROW);
		previewColor.setAlphaF(previewColor.alphaF() * 0.6f);
		paintArrow(painter, annotationStartSquare, annotationCurrentSquare, previewColor);
	}
}

//a rounded outline just inside the square, coming and going with flashLevel
void BoardWidget::paintFlash(QPainter& painter) const {
	if (!isValidSquare(flashedSquare) || flashLevel <= 0) {
		return;
	}
	const qreal width = getSquareSize() * FLASH_WIDTH;
	QColor color = getColor(ColorRole::ENGINE_ARROW);
	color.setAlpha(static_cast<int>(std::lround(FLASH_ALPHA * flashLevel)));
	painter.save();
	painter.setPen(QPen(color, width));
	painter.setBrush(Qt::NoBrush);
	const QRectF rect = getSquareRect(flashedSquare).adjusted(width / 2, width / 2, -width / 2, -width / 2);
	painter.drawRoundedRect(rect, width, width);
	painter.restore();
}

void BoardWidget::paintDraggedPiece(QPainter& painter) const {
	Color color;
	PieceType type;
	if (inputState == InputState::DRAGGING && getPieceAt(selectedSquare, color, type)) {
		paintPiece(painter, color, type, dragCursor);
	}
}

void BoardWidget::paintPiece(QPainter& painter, Color color, PieceType type, const QPointF& center) const {
	paintPiece(painter, color, type, center, getSquareSize() * PIECE_SCALE);
}

//scale: the king's height in pixels
void BoardWidget::paintPiece(QPainter& painter, Color color, PieceType type, const QPointF& center, qreal scale) const {
	if (type < PAWN || type > KING) {
		return;
	}
	const PieceShapes& shapes = getPieceShapes();

	QTransform transform;
	transform.translate(center.x(), center.y());
	transform.scale(scale, scale);
	const QPainterPath solid = transform.map(shapes.solid[type]);
	const QPainterPath detail = transform.map(shapes.detail[type]);

	if (color == WHITE) {
		painter.fillPath(solid, WHITE_PIECE_FILL);
		if (detail.isEmpty()) {
			painter.strokePath(solid, QPen(WHITE_PIECE_DETAIL, std::max(1.0, scale * 0.015)));
		} else {
			painter.fillPath(detail, WHITE_PIECE_DETAIL);
		}
	} else {
		painter.fillPath(solid, BLACK_PIECE_FILL);
		painter.strokePath(solid, QPen(BLACK_PIECE_OUTLINE, std::max(1.0, scale * 0.012)));
	}
}

void BoardWidget::paintArrow(QPainter& painter, Square source, Square destination, const QColor& color) const {
	if (!isValidSquare(source) || !isValidSquare(destination) || source == destination) {
		return;
	}
	const qreal size = getSquareSize();
	const qreal shaftWidth = size * 0.2;
	const qreal headLength = size * 0.45;
	const qreal headWidth = size * 0.5;

	const QPointF start = getSquareCenter(source);
	const QPointF tip = getSquareCenter(destination);
	std::vector<QPointF> points = {start};

	const int fileDistance = std::abs(getFile(destination) - getFile(source));
	const int rankDistance = std::abs(getRank(destination) - getRank(source));
	if ((fileDistance == 1 && rankDistance == 2) || (fileDistance == 2 && rankDistance == 1)) {
		//long leg first
		const bool longLegVertical = rankDistance == 2;
		points.push_back(longLegVertical ? QPointF(start.x(), tip.y()) : QPointF(tip.x(), start.y()));
	}

	const QPointF lastCorner = points.back();
	const QLineF lastSegment(lastCorner, tip);
	if (lastSegment.length() <= headLength) {
		return;
	}
	const QPointF direction = (tip - lastCorner) / lastSegment.length();
	const QPointF normal(-direction.y(), direction.x());
	const QPointF headBase = tip - direction * headLength;

	QPainterPath shaftLine(points.front());
	for (std::size_t index = 1; index < points.size(); ++index) {
		shaftLine.lineTo(points[index]);
	}
	shaftLine.lineTo(headBase);

	QPainterPathStroker stroker;
	stroker.setWidth(shaftWidth);
	stroker.setCapStyle(Qt::FlatCap);
	stroker.setJoinStyle(Qt::MiterJoin);
	QPainterPath arrow = stroker.createStroke(shaftLine);

	QPainterPath head;
	head.moveTo(tip);
	head.lineTo(headBase + normal * (headWidth / 2));
	head.lineTo(headBase - normal * (headWidth / 2));
	head.closeSubpath();

	arrow = arrow.united(head);
	arrow.setFillRule(Qt::WindingFill);
	painter.fillPath(arrow, color);
}

//above and below the board, beside each player: the opponent's pieces that player has taken (most valuable first,
//equal ones overlapping), then "+n" on the side that is ahead in material.
//The position is all there is, so taken pieces are what is missing from the start; a promoted piece beyond the
//starting count stands for a pawn that wasn't taken
void BoardWidget::paintMaterial(QPainter& painter) const {
	std::array<std::array<int, 6>, 2> captured{};
	std::array<int, 2> material{};
	for (const Color color : {WHITE, BLACK}) {
		int promoted = 0;
		for (int type = PAWN; type <= KING; ++type) {
			const int count = std::popcount(position.pieces[color][type]);
			material[color] += count * MATERIAL_VALUES[static_cast<std::size_t>(type)];
			if (type != PAWN) {
				promoted += std::max(0, count - START_COUNTS[static_cast<std::size_t>(type)]);
			}
			captured[color][static_cast<std::size_t>(type)] = std::max(0, START_COUNTS[static_cast<std::size_t>(type)] - count);
		}
		captured[color][PAWN] = std::max(0, START_COUNTS[PAWN] - std::popcount(position.pieces[color][PAWN]) - promoted);
	}

	const QRect board = getBoardRect();
	const qreal strip = getMaterialStripHeight();
	const qreal icon = strip * MATERIAL_ICON;
	QFont font = painter.font();
	font.setPixelSize(std::max(8, static_cast<int>(strip * 0.55)));
	font.setBold(true);
	painter.setFont(font);
	QColor text = palette().color(QPalette::Text);
	text.setAlpha(200);

	for (const Color side : {orientation, orientation == WHITE ? BLACK : WHITE}) {
		const Color opponent = side == WHITE ? BLACK : WHITE;
		const bool bottom = side == orientation;
		const qreal centerY = bottom ? board.bottom() + 1 + strip / 2 : board.top() - strip / 2;
		qreal x = board.left() + icon * 0.4;
		for (const PieceType type : {QUEEN, ROOK, BISHOP, KNIGHT, PAWN}) {
			const int count = captured[opponent][static_cast<std::size_t>(type)];
			for (int index = 0; index < count; ++index) {
				paintPiece(painter, opponent, type, QPointF(x, centerY), icon);
				x += icon * 0.42;
			}
			if (count > 0) {
				x += icon * 0.4;
			}
		}
		const int lead = material[side] - material[opponent];
		if (lead > 0) {
			painter.setPen(text);
			painter.drawText(QRectF(x - icon * 0.3, centerY - strip / 2, board.width(), strip),
				Qt::AlignLeft | Qt::AlignVCenter, QString("+%1").arg(lead));
		}
	}
}

void BoardWidget::mousePressEvent(QMouseEvent* event) {
	const QPointF cursor = event->position();
	const Square square = getSquareAt(cursor);

	if (event->button() == Qt::RightButton) {
		if (inputState == InputState::DRAGGING) {
			endInteraction(true);	//right click cancels a drag
		}
		annotationStartSquare = square;
		annotationCurrentSquare = square;
		annotationGhost = event->modifiers().testFlag(Qt::ShiftModifier);
		update();
		return;
	}

	if (event->button() == Qt::LeftButton) {
		annotationStartSquare = NO_SQUARE;
		annotationCurrentSquare = NO_SQUARE;
		if (!userHighlights.empty() || !userArrows.empty() || !userGhostMoves.empty()) {
			userHighlights.clear();
			userArrows.clear();
			userGhostMoves.clear();
			emitUserAnnotations();
		}
		if (interactive || isPremoving()) {
			handleLeftPress(square, cursor);
		}
		update();
	}
}

void BoardWidget::mouseMoveEvent(QMouseEvent* event) {
	if (inputState == InputState::DRAGGING) {
		dragCursor = event->position();
		update();
	}
	if ((event->buttons() & Qt::RightButton) && isValidSquare(annotationStartSquare)) {
		const Square square = getSquareAt(event->position());
		if (square != annotationCurrentSquare) {
			annotationCurrentSquare = square;
			update();
		}
	}
}

void BoardWidget::mouseReleaseEvent(QMouseEvent* event) {
	const Square square = getSquareAt(event->position());
	if (event->button() == Qt::LeftButton && (interactive || isPremoving())) {
		handleLeftRelease(square);
	} else if (event->button() == Qt::RightButton) {
		handleRightRelease(square);
	}
	update();
}

void BoardWidget::handleLeftPress(Square square, const QPointF& cursor) {
	if (!isValidSquare(square)) {
		premove.reset();
		endInteraction(true);
		return;
	}
	Color color;
	PieceType type;
	const bool hasPiece = getPieceAt(square, color, type);
	if (isPremoving() && inputState == InputState::IDLE && (!hasPiece || color != *premoveSide)) {
		premove.reset();	//a left click anywhere else drops the premove
		return;
	}

	switch (inputState) {
		case InputState::IDLE:
			if (hasPiece) {
				beginDrag(square, cursor, false);
			}
			break;

		case InputState::DIRTY_SELECT: {
			if (square == selectedSquare) {
				beginDrag(square, cursor, true);
				break;
			}
			Color selectedColor;
			PieceType selectedType;
			const bool selectedHasPiece = getPieceAt(selectedSquare, selectedColor, selectedType);
			const bool isListedMove = !getLegalMovesBetween(selectedSquare, square).empty();
			if (!isListedMove && hasPiece && selectedHasPiece && color == selectedColor) {
				beginDrag(square, cursor, false);	//switch to another own piece
				break;
			}
			attemptMove(selectedSquare, square);
			break;
		}

		case InputState::DRAGGING:
			break;
	}
}

void BoardWidget::handleLeftRelease(Square square) {
	if (inputState != InputState::DRAGGING) {
		return;
	}
	if (square == selectedSquare) {
		if (dragStartedFromDirtySelect) {
			endInteraction(true);	//clicked again: deselect
		} else {
			inputState = InputState::DIRTY_SELECT;	//dirty select: wait for the target click
			unsetCursor();
		}
	} else if (!isValidSquare(square)) {
		endInteraction(true);
	} else {
		attemptMove(selectedSquare, square);
	}
}

void BoardWidget::handleRightRelease(Square square) {
	if (isValidSquare(annotationStartSquare) && isValidSquare(square)) {
		if (square == annotationStartSquare) {
			toggleUserHighlight(Highlight(square));
		} else {
			toggleUserArrow(Arrow(annotationStartSquare, square), annotationGhost);
		}
	}
	annotationStartSquare = NO_SQUARE;
	annotationCurrentSquare = NO_SQUARE;
	annotationGhost = false;
}

void BoardWidget::beginDrag(Square square, const QPointF& cursor, bool fromDirtySelect) {
	const bool selectionChanged = selectedSquare != square;
	selectedSquare = square;
	inputState = InputState::DRAGGING;
	dragStartedFromDirtySelect = fromDirtySelect;
	dragCursor = cursor;
	setCursor(Qt::ClosedHandCursor);
	if (selectionChanged && !isPremoving()) {	//a premove has no legal moves to show yet
		emit squareSelected(square);
	}
}

void BoardWidget::endInteraction(bool notify) {
	const bool hadSelection = isValidSquare(selectedSquare);
	inputState = InputState::IDLE;
	selectedSquare = NO_SQUARE;
	dragStartedFromDirtySelect = false;
	unsetCursor();
	update();
	if (notify && hadSelection) {
		emit selectionCleared();
	}
}

void BoardWidget::attemptMove(Square source, Square destination) {
	if (isPremoving()) {	//kept until the other side has moved, checked then
		premove = Arrow(source, destination);
		endInteraction(false);
		return;
	}
	const std::vector<Move> candidates = getLegalMovesBetween(source, destination);
	std::optional<Move> move;

	if (candidates.empty()) {
		move = makeMove(source, destination);
	} else if (candidates.size() == 1) {
		move = candidates.front();
	} else {
		inputState = InputState::DIRTY_SELECT;	//piece back on its square while the menu is open
		unsetCursor();
		repaint();
		move = choosePromotion(candidates);	//several matches: promotion
	}

	endInteraction(true);
	if (move) {
		emit moveAttempted(*move);
	}
}

std::optional<Move> BoardWidget::choosePromotion(std::vector<Move> candidates) {
	std::sort(candidates.begin(), candidates.end(), [](Move first, Move second) {
		return getPromotionType(first) > getPromotionType(second);
	});

	QMenu menu(this);
	for (Move candidate : candidates) {
		QAction* action = menu.addAction(getPieceName(getPromotionType(candidate)));
		action->setData(QVariant::fromValue(static_cast<uint>(candidate)));
	}
	const QAction* chosen = menu.exec(QCursor::pos());
	if (chosen == nullptr) {
		return std::nullopt;
	}
	return static_cast<Move>(chosen->data().toUInt());
}

void BoardWidget::toggleUserHighlight(Highlight highlight) {
	const auto found = std::find(userHighlights.begin(), userHighlights.end(), highlight);
	if (found != userHighlights.end()) {
		userHighlights.erase(found);
	} else {
		userHighlights.push_back(highlight);
	}
	emitUserAnnotations();
	update();
}

//drawing the same move again takes it away; drawing it as the other kind turns it into that kind
void BoardWidget::toggleUserArrow(Arrow arrow, bool ghost) {
	std::vector<Arrow>& sameKind = ghost ? userGhostMoves : userArrows;
	std::vector<Arrow>& otherKind = ghost ? userArrows : userGhostMoves;
	const auto found = std::find(sameKind.begin(), sameKind.end(), arrow);
	if (found != sameKind.end()) {
		sameKind.erase(found);
	} else {
		std::erase(otherKind, arrow);
		sameKind.push_back(arrow);
	}
	emitUserAnnotations();
	update();
}

void BoardWidget::emitUserAnnotations() {
	emit userAnnotationsChanged(userHighlights, getUserArrows());
}

bool BoardWidget::isPremoving() const {
	return premoveSide.has_value() && position.side_to_move != *premoveSide;
}
