#include "BoardState.hpp"

#include <algorithm>
#include <cassert>

#include "Bitboard.hpp"
#include "AttackDetector.hpp"

void BoardState::updateOccupanciesToMatchPieceBB() {
    position.color_occupancy[WHITE] = position.color_occupancy[BLACK] = 0;
	for (int color = WHITE; color <= BLACK; ++color)
		for (int piece = PAWN; piece <= KING; ++piece)
			position.color_occupancy[color] |= position.pieces[color][piece];
	position.total_occupancy = position.color_occupancy[WHITE] | position.color_occupancy[BLACK];
}

void BoardState::setStartingPosition() {
	position.pieces[WHITE][PAWN] = 0x000000000000FF00ULL;
	position.pieces[WHITE][KNIGHT] = 0x0000000000000042ULL;
	position.pieces[WHITE][BISHOP] = 0x0000000000000024ULL;
	position.pieces[WHITE][ROOK] = 0x0000000000000081ULL;
	position.pieces[WHITE][QUEEN] = 0x0000000000000008ULL;
	position.pieces[WHITE][KING] = 0x0000000000000010ULL;

	position.pieces[BLACK][PAWN] = 0x00FF000000000000ULL;
	position.pieces[BLACK][KNIGHT] = 0x4200000000000000ULL;
	position.pieces[BLACK][BISHOP] = 0x2400000000000000ULL;
	position.pieces[BLACK][ROOK] = 0x8100000000000000ULL;
	position.pieces[BLACK][QUEEN] = 0x0800000000000000ULL;
	position.pieces[BLACK][KING] = 0x1000000000000000ULL;

	position.color_occupancy[WHITE] =
		position.pieces[WHITE][PAWN] |
		position.pieces[WHITE][KNIGHT] |
		position.pieces[WHITE][BISHOP] |
		position.pieces[WHITE][ROOK] |
		position.pieces[WHITE][QUEEN] |
		position.pieces[WHITE][KING];
	position.color_occupancy[BLACK] =
		position.pieces[BLACK][PAWN] |
		position.pieces[BLACK][KNIGHT] |
		position.pieces[BLACK][BISHOP] |
		position.pieces[BLACK][ROOK] |
		position.pieces[BLACK][QUEEN] |
		position.pieces[BLACK][KING];

	position.total_occupancy =
		position.color_occupancy[WHITE] |
		position.color_occupancy[BLACK];

	//misc game state
	position.side_to_move = WHITE;
	position.castling_rights = 0b1111;
	position.ep_square = NO_SQUARE;
	position.reversible_halfmove_clock = 0;

	position.fullmove_counter = 1;

	position.hash_key = Zobrist::computeKeyFromScratch(position);
}

const Position& BoardState::getPosition() const {
	return position;
}

bool BoardState::makeMove(Move m) {
	Position undo_state{ this->position };
	undoable_history.push_back(undo_state);

	const CastlingInfo old_castling = position.castling_rights;
	const Square old_ep = position.ep_square;

	//decode move
	Square source = m & 0x3f;
	Square destination = (m >> 6) & 0x3f;

	PieceType promo_piece_type = static_cast<PieceType>((m >> 15) & 0x7);
	if (promo_piece_type < KNIGHT || promo_piece_type > QUEEN)
		promo_piece_type = QUEEN;	//no valid promotion type given

	//TODO: assert wether this is too runtime inefficient
	PieceType moving_piece_type{};
	for (int i = 0; i < 6; ++i)
		if (position.pieces[position.side_to_move][i] & BB::oneSquareBB(source)) {
			moving_piece_type = static_cast<PieceType>(i);
			break;
		}

	PieceType captured_piece_type{};
	bool has_captured_piece = false;
	for (int i = 0; i < 6; ++i) {
		if (position.pieces[!position.side_to_move][i] & BB::oneSquareBB(destination)) {
			captured_piece_type = static_cast<PieceType>(i);
			has_captured_piece = true;
			break;
		}
	}

	bool is_ep = (moving_piece_type == PAWN && destination == position.ep_square);
	bool is_capture = has_captured_piece || is_ep;
	bool is_castle = moving_piece_type == KING &&
		(destination == source + 2 || source == destination + 2);
	bool is_promo = moving_piece_type == PAWN &&
		(destination >= 56 || destination < 8);

	//remove old piece
	position.hash_key ^= Zobrist::pieceSquare[position.side_to_move][moving_piece_type][source];
	position.color_occupancy[position.side_to_move] &= ~BB::oneSquareBB(source);
	position.pieces[position.side_to_move][moving_piece_type] &= ~BB::oneSquareBB(source);

	//apply move
	if (is_castle) {
		const int home_rank = position.side_to_move == WHITE ? 0 : 56;
		const bool is_castling_king_side = destination > source;
		const Square rook_source = home_rank + (is_castling_king_side ? 7 : 0);
		const Square rook_destination = home_rank + (is_castling_king_side ? 5 : 3);

		position.hash_key ^= Zobrist::pieceSquare[position.side_to_move][KING][destination];
		position.hash_key ^= Zobrist::pieceSquare[position.side_to_move][ROOK][rook_source] 
						   ^ Zobrist::pieceSquare[position.side_to_move][ROOK][rook_destination];

		position.pieces[position.side_to_move][KING] |= BB::oneSquareBB(destination);
		position.pieces[position.side_to_move][ROOK] &= ~BB::oneSquareBB(rook_source);
		position.pieces[position.side_to_move][ROOK] |= BB::oneSquareBB(rook_destination);

		position.castling_rights &= position.side_to_move == WHITE ? REVOKE_WHITE_CASTLES : REVOKE_BLACK_CASTLES;
	}
	else {//!is_castle
		if (is_promo) {
			if (is_capture) {
				position.hash_key ^= Zobrist::pieceSquare[!(position.side_to_move)][captured_piece_type][destination];
				position.pieces[!position.side_to_move][captured_piece_type] &= ~BB::oneSquareBB(destination);
			}
			position.hash_key ^= Zobrist::pieceSquare[position.side_to_move][promo_piece_type][destination];
			position.pieces[position.side_to_move][promo_piece_type] |= BB::oneSquareBB(destination);
		}
		else {
			if (is_capture && !is_ep) {
				position.hash_key ^= Zobrist::pieceSquare[!(position.side_to_move)][captured_piece_type][destination];
				position.pieces[!position.side_to_move][captured_piece_type] &= ~BB::oneSquareBB(destination);
			}
			else if (is_ep) {
				const Square captured_square = position.side_to_move == WHITE ? destination - 8 : destination + 8;
				position.hash_key ^= Zobrist::pieceSquare[!(position.side_to_move)][PAWN][captured_square];
				position.pieces[!position.side_to_move][PAWN] &= ~BB::oneSquareBB(captured_square);
			}

			//quiet move
			position.hash_key ^= Zobrist::pieceSquare[position.side_to_move][moving_piece_type][destination];
			position.pieces[position.side_to_move][moving_piece_type] |= BB::oneSquareBB(destination);

			//keep in mind we are not castling right now
			if (moving_piece_type == KING)
				position.castling_rights &= position.side_to_move == WHITE ?
				REVOKE_WHITE_CASTLES :
				REVOKE_BLACK_CASTLES;
			else if (moving_piece_type == ROOK) {
				if (source == (position.side_to_move == WHITE ? WHITE_LEFT_ROOK_HOME_SQUARE : BLACK_LEFT_ROOK_HOME_SQUARE))
					position.castling_rights &= (position.side_to_move == WHITE) ? REVOKE_WHITE_LONG_CASTLE : REVOKE_BLACK_LONG_CASTLE;
				if (source == (position.side_to_move == WHITE ? WHITE_RIGHT_ROOK_HOME_SQUARE : BLACK_RIGHT_ROOK_HOME_SQUARE))
					position.castling_rights &= (position.side_to_move == WHITE) ? REVOKE_WHITE_SHORT_CASTLE : REVOKE_BLACK_SHORT_CASTLE;
			}
		}

		//captured rook on its home square, also for promotion captures
		if (has_captured_piece && captured_piece_type == ROOK) {
			if (destination == (position.side_to_move == WHITE ? 56 : 0))
				position.castling_rights &= position.side_to_move == WHITE ? 0b1011 : 0b1110;
			if (destination == (position.side_to_move == WHITE ? 63 : 7))
				position.castling_rights &= position.side_to_move == WHITE ? 0b0111 : 0b1101;
		}
	}

	//TODO: assert wether this is too runtime inefficient
	updateOccupanciesToMatchPieceBB();

	position.ep_square = NO_SQUARE;
	if (moving_piece_type == PAWN && destination > source + 8 &&
		destination == source + 16)
		position.ep_square = source + 8;
	else if (moving_piece_type == PAWN && source > destination + 8 &&
		source == destination + 16)
		position.ep_square = source - 8;

	if (moving_piece_type == PAWN || is_capture || is_ep)
		position.reversible_halfmove_clock = 0;
	else
		++position.reversible_halfmove_clock;


	position.hash_key ^= Zobrist::castling[old_castling] 
		^ Zobrist::castling[position.castling_rights];
	if (old_ep != NO_SQUARE){
		position.hash_key ^= Zobrist::epFile[old_ep & 7];
	}
	if (position.ep_square != NO_SQUARE) {
		position.hash_key ^= Zobrist::epFile[position.ep_square & 7];
	}
	position.hash_key ^= Zobrist::sideToMove;


	position.side_to_move = !position.side_to_move;
	if (position.side_to_move == WHITE)
		++position.fullmove_counter;

	assert(position.hash_key == Zobrist::computeKeyFromScratch(position));
	return true;
}

//"passing" isn't legal chess: this only exists for the search (null move pruning)
void BoardState::makeNullMove() {
	undoable_history.push_back(position);

	if (position.ep_square != NO_SQUARE) {	//the en passant chance is gone after any move, a pass too
		position.hash_key ^= Zobrist::epFile[position.ep_square & 7];
		position.ep_square = NO_SQUARE;
	}
	position.hash_key ^= Zobrist::sideToMove;
	position.side_to_move = !position.side_to_move;
	position.reversible_halfmove_clock = 0;	//a pass isn't a real move: repetitions don't count across it

	assert(position.hash_key == Zobrist::computeKeyFromScratch(position));
}

int BoardState::unmakeMove() {
	Position undo_state = undoable_history.back();

	this->position = undo_state;

	undoable_history.pop_back();

	return true;
}

namespace {
	//same position in the sense of the repetition rule: the clocks don't count
	bool isSamePosition(const Position& a, const Position& b) {
		if (a.hash_key != b.hash_key) return false;

		for (int color = WHITE; color <= BLACK; ++color)
			for (int piece = PAWN; piece <= KING; ++piece)
				if (a.pieces[color][piece] != b.pieces[color][piece])
					return false;
		return a.side_to_move == b.side_to_move
			&& a.castling_rights == b.castling_rights
			&& a.ep_square == b.ep_square;
	}

	bool isInsufficientMaterial(const Position& pos) {
		constexpr Bitboard LIGHT_SQUARES = 0x55AA55AA55AA55AAULL;
		const Bitboard heavy_or_pawns = pos.pieces[WHITE][PAWN] | pos.pieces[BLACK][PAWN]
			| pos.pieces[WHITE][ROOK] | pos.pieces[BLACK][ROOK]
			| pos.pieces[WHITE][QUEEN] | pos.pieces[BLACK][QUEEN];
		if (heavy_or_pawns)
			return false;
		const Bitboard knights = pos.pieces[WHITE][KNIGHT] | pos.pieces[BLACK][KNIGHT];
		const Bitboard bishops = pos.pieces[WHITE][BISHOP] | pos.pieces[BLACK][BISHOP];
		if (BB::popCount(knights | bishops) <= 1)	//K vs K, K+N vs K, K+B vs K
			return true;
		//only bishops, all on the same square color: nobody can ever mate
		return !knights && (!(bishops & LIGHT_SQUARES) || !(bishops & ~LIGHT_SQUARES));
	}
}

GameStatus BoardState::getGameStatus(const MoveList& legalMoves) const {
	//no moves first: a mate on the 100th halfmove still counts as mate
	if (legalMoves.count == 0) {
		if (isInCheck(position.side_to_move, position))
			return { position.side_to_move == WHITE ? GameResult::BLACK_WIN : GameResult::WHITE_WIN, GameEndingReason::CHECKMATE };
		return { GameResult::DRAW, GameEndingReason::STALEMATE };
	}

	return getDrawStatus();
}

GameStatus BoardState::getDrawStatus() const {
	if (isInsufficientMaterial(position))
		return { GameResult::DRAW, GameEndingReason::INSUFFICIENT_MATERIAL };

	if (position.reversible_halfmove_clock >= 100)
		return { GameResult::DRAW, GameEndingReason::FIFTY_MOVE_RULE };

	//threefold: only positions since the last pawn move or capture can repeat, and only with the same side to move
	int earlier_occurrences = 0;
	const std::size_t reach = std::min<std::size_t>(position.reversible_halfmove_clock, undoable_history.size());
	for (std::size_t plies_back = 2; plies_back <= reach; plies_back += 2) {
		if (isSamePosition(undoable_history[undoable_history.size() - plies_back], position)
			&& ++earlier_occurrences >= 2)
			return { GameResult::DRAW, GameEndingReason::REPETITION };
	}

	return {};
}
