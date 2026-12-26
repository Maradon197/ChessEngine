#ifndef BOARDWIDGET_HPP
#define BOARDWIDGET_HPP

#include <array>
#include <optional>
#include <vector>

#include <QColor>
#include <QImage>
#include <QWidget>

#include "DataTypes.hpp"
#include "GuiTypes.hpp"

class Doorman;
class QPainter;
class QVariantAnimation;

class BoardWidget : public QWidget {
	Q_OBJECT

public:
	explicit BoardWidget(Doorman& doorman, QWidget* parent = nullptr);

	void setPosition(const Position& position);
	const Position& getPosition() const;
	void playMove(Move move);

	void setLegalMoves(const MoveList& legalMoves);
	void clearLegalMoves();

	void setLastMove(Move move);
	void clearLastMove();

	void setOrientation(Color bottomColor);
	Color getOrientation() const;

	void setInteractive(bool interactive);
	bool isInteractive() const;

	void setUserHighlights(const std::vector<Highlight>& highlights);
	void setUserArrows(const std::vector<Arrow>& arrows);
	void clearUserAnnotations();
	const std::vector<Highlight>& getUserHighlights() const;
	std::vector<Arrow> getUserArrows() const;	//the arrows, then the ghost moves

	void setEngineHighlights(const std::vector<Highlight>& highlights);
	void setEngineArrows(const std::vector<Arrow>& arrows);
	void setEvidence(const Evidence& evidence);	//what a component is about, in its color
	void clearEngineAnnotations();

	//premoves: while it is not this side's turn, its pieces can still be moved; the move is kept (one at a time) and
	//shown, takePremove() hands it out once the other side has moved, playPremove() then tries it like a user move
	//nullopt: no premoves (the analysis, no game running), also drops a premove that is waiting
	void setPremoveSide(std::optional<Color> side);
	std::optional<Arrow> takePremove();
	void playPremove(Arrow premove);	//needs the legal moves of its source square, a promotion asks for the piece

	//a short pulse of an outline around a square, e.g. where the engine's piece is about to leave
	void flashSquare(Square square, int durationMs);

	//board control under the squares: a grayscale field (rank 8 at the top, mid grey = nobody's), blended into the
	//square colours; it fades over when replaced. A null image takes the tint away
	void setControlField(const QImage& field);
	void setControlTintStrength(qreal strength);	//0 nothing .. 1 a full overlay

	void setColor(ColorRole role, const QColor& color);
	const QColor& getColor(ColorRole role) const;

	QSize sizeHint() const override;
	static int getWidthForHeight(int height);	//as wide as the board gets at this height, more stays empty

signals:
	void moveAttempted(Move move);
	void squareSelected(Square square);
	void selectionCleared();
	void userAnnotationsChanged(const std::vector<Highlight>& highlights, const std::vector<Arrow>& arrows);

protected:
	void paintEvent(QPaintEvent* event) override;
	void mousePressEvent(QMouseEvent* event) override;
	void mouseMoveEvent(QMouseEvent* event) override;
	void mouseReleaseEvent(QMouseEvent* event) override;

private:
	enum class InputState {IDLE, DRAGGING, DIRTY_SELECT};

	//the user's arrows as ghost pieces: where the moved pieces end up, which pieces are greyed out (moved away),
	//which are hidden (taken), and the arrows that move no piece (from an empty square), which stay arrows
	struct UserGhost {
		Square square = NO_SQUARE;
		Color color = WHITE;
		PieceType type = PAWN;
		bool preview = false;	//the drag in progress
	};
	struct UserGhostLayout {
		std::vector<UserGhost> ghosts;
		Bitboard faded = 0;
		Bitboard hidden = 0;
		std::vector<Arrow> arrows;
		bool previewIsArrow = false;
	};
	UserGhostLayout getUserGhostLayout() const;

	int getSquareSize() const;
	qreal getMaterialStripHeight() const;	//above and below the board: the captured pieces
	QRect getBoardRect() const;
	QRectF getSquareRect(Square square) const;
	QPointF getSquareCenter(Square square) const;
	Square getSquareAt(const QPointF& point) const;

	bool getPieceAt(Square square, Color& color, PieceType& type) const;
	std::vector<Move> getLegalMovesFrom(Square source) const;
	std::vector<Move> getLegalMovesBetween(Square source, Square destination) const;

	void paintBoard(QPainter& painter) const;
	void paintControlTint(QPainter& painter) const;
	void paintCoordinates(QPainter& painter) const;
	void paintFlash(QPainter& painter) const;
	void paintSelections(QPainter& painter) const;
	void paintPieces(QPainter& painter, Bitboard movedAway, Bitboard hidden) const;
	void paintLegalMoves(QPainter& painter) const;
	void paintArrows(QPainter& painter, const UserGhostLayout& layout) const;
	void paintDraggedPiece(QPainter& painter) const;
	void paintPiece(QPainter& painter, Color color, PieceType type, const QPointF& center) const;
	void paintPiece(QPainter& painter, Color color, PieceType type, const QPointF& center, qreal scale) const;
	void paintGhosts(QPainter& painter, const UserGhostLayout& layout) const;
	void paintMaterial(QPainter& painter) const;
	void paintArrow(QPainter& painter, Square source, Square destination, const QColor& color, qreal thickness = 1) const;

	void handleLeftPress(Square square, const QPointF& cursor);
	void handleLeftRelease(Square square);
	void handleRightRelease(Square square);
	void beginDrag(Square square, const QPointF& cursor, bool fromDirtySelect);
	void endInteraction(bool notify);
	void attemptMove(Square source, Square destination);
	std::optional<Move> choosePromotion(std::vector<Move> candidates);
	void toggleUserHighlight(Highlight highlight);
	void toggleUserArrow(Arrow arrow, bool ghost);
	void emitUserAnnotations();
	bool isPremoving() const;	//it is the premove side's opponent's turn: left-drags make premoves

	std::array<QColor, COLOR_ROLE_COUNT> colors;
	Position position{};
	MoveList legalMoves{};
	std::optional<Move> lastMove;
	Color orientation = WHITE;
	bool interactive = true;

	std::vector<Highlight> userHighlights;
	std::vector<Arrow> userArrows;	//right-drags
	std::vector<Arrow> userGhostMoves;	//shift + right-drags: the piece as a ghost on the target square
	std::vector<Highlight> engineHighlights;
	std::vector<Arrow> engineArrows;
	Evidence evidence;

	InputState inputState = InputState::IDLE;
	Square selectedSquare = NO_SQUARE;
	bool dragStartedFromDirtySelect = false;
	QPointF dragCursor;
	Square annotationStartSquare = NO_SQUARE;
	Square annotationCurrentSquare = NO_SQUARE;
	bool annotationGhost = false;	//shift was held when the right button went down

	std::optional<Color> premoveSide;
	std::optional<Arrow> premove;

	QVariantAnimation* flash = nullptr;
	Square flashedSquare = NO_SQUARE;
	qreal flashLevel = 0;	//0 invisible, 1 strongest

	QImage controlField;
	QImage previousControlField;	//faded out while controlField fades in
	QVariantAnimation* controlFade = nullptr;
	qreal controlFadeProgress = 1;
	qreal controlTintStrength = 0.8;
};

#endif
