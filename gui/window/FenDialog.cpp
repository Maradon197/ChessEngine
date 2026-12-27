#include "FenDialog.hpp"

#include <QApplication>
#include <QClipboard>
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "DataTypes.hpp"
#include "Bitboard.hpp"

#include "AttackDetector.hpp"
#include "Fen.hpp"

namespace {

//why the engine can't play on from this position, empty if it can
QString findProblem(const Position& position) {
	constexpr Bitboard BACK_RANKS = 0xFF000000000000FFULL;
	constexpr int MAX_PIECES = 16;	//per side, more could overflow the move list
	for (Color color : {WHITE, BLACK}) {
		const QString side = color == WHITE ? QObject::tr("White") : QObject::tr("Black");
		if (BB::popCount(position.pieces[color][KING]) != 1) {
			return QObject::tr("%1 needs exactly one king.").arg(side);
		}
		if (position.pieces[color][PAWN] & BACK_RANKS) {
			return QObject::tr("%1 has a pawn on the first or last rank.").arg(side);
		}
		if (BB::popCount(position.color_occupancy[color]) > MAX_PIECES) {
			return QObject::tr("%1 has more than 16 pieces.").arg(side);
		}
	}
	if (isInCheck(!position.side_to_move, position)) {
		return QObject::tr("The side that just moved is still in check.");
	}
	return {};
}

//many FENs claim castling or en passant rights the board doesn't allow: those are dropped
void dropImpossibleRights(Position& position) {
	const auto has = [&](Color color, PieceType type, int square) {
		return (position.pieces[color][type] & BB::oneSquareBB(static_cast<Square>(square))) != 0;
	};
	if (!has(WHITE, KING, 4)) position.castling_rights &= REVOKE_WHITE_CASTLES;
	if (!has(WHITE, ROOK, WHITE_LEFT_ROOK_HOME_SQUARE)) position.castling_rights &= REVOKE_WHITE_LONG_CASTLE;
	if (!has(WHITE, ROOK, WHITE_RIGHT_ROOK_HOME_SQUARE)) position.castling_rights &= REVOKE_WHITE_SHORT_CASTLE;
	if (!has(BLACK, KING, 60)) position.castling_rights &= REVOKE_BLACK_CASTLES;
	if (!has(BLACK, ROOK, BLACK_LEFT_ROOK_HOME_SQUARE)) position.castling_rights &= REVOKE_BLACK_LONG_CASTLE;
	if (!has(BLACK, ROOK, BLACK_RIGHT_ROOK_HOME_SQUARE)) position.castling_rights &= REVOKE_BLACK_SHORT_CASTLE;

	if (position.ep_square != NO_SQUARE) {
		//the enemy pawn just went from behind the square to in front of it, both others are empty
		const bool whiteToMove = position.side_to_move == WHITE;
		const int square = position.ep_square;
		const int forward = whiteToMove ? 8 : -8;
		const bool possible = square / 8 == (whiteToMove ? 5 : 2) && has(!position.side_to_move, PAWN, square - forward)
			&& !(position.total_occupancy & (BB::oneSquareBB(static_cast<Square>(square)) | BB::oneSquareBB(static_cast<Square>(square + forward))));
		if (!possible) position.ep_square = NO_SQUARE;
	}
}

} // !namespace

std::optional<Position> FenDialog::askForPosition(QWidget* parent) {
	FenDialog dialog(parent);
	return dialog.exec() == QDialog::Accepted ? std::optional<Position>(dialog.position) : std::nullopt;
}

FenDialog::FenDialog(QWidget* parent)
	: QDialog(parent) {
	setWindowTitle(tr("Set up a position"));
	setMinimumWidth(560);
	auto* layout = new QVBoxLayout(this);
	auto* hint = new QLabel(tr("Paste a position in FEN notation. It opens in the analysis and replaces the moves on the board."), this);
	hint->setWordWrap(true);
	layout->addWidget(hint);

	input = new QLineEdit(this);
	input->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
	input->setPlaceholderText(fen::START);
	const QString clipboard = QApplication::clipboard()->text().trimmed();
	if (fen::parse(clipboard.toStdString())) {	//a FEN already: save the user the pasting
		input->setText(clipboard);
	}
	layout->addWidget(input);

	error = new QLabel(this);
	error->setWordWrap(true);
	error->setStyleSheet("color: #d0453a;");
	error->hide();
	layout->addWidget(error);

	auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
	QPushButton* setUpButton = buttons->addButton(tr("Set up"), QDialogButtonBox::ActionRole);	//closes only through tryAccept
	setUpButton->setDefault(true);
	layout->addWidget(buttons);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	connect(setUpButton, &QPushButton::clicked, this, &FenDialog::tryAccept);
	connect(input, &QLineEdit::textChanged, error, &QLabel::hide);
	input->setFocus();
}

void FenDialog::tryAccept() {
	const std::optional<Position> parsed = fen::parse(input->text().toStdString());
	const QString problem = parsed ? findProblem(*parsed) : tr("This is not a valid FEN.");
	if (!problem.isEmpty()) {
		error->setText(problem);
		error->show();
		return;
	}
	position = *parsed;
	dropImpossibleRights(position);
	accept();
}
