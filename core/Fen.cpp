#include "Fen.hpp"

#include <cctype>
#include <sstream>

namespace fen {

namespace {
	constexpr const char* PIECE_LETTERS = "pnbrqk";

	int pieceFromLetter(char c) {
		const char lower = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		for (int type = PAWN; type <= KING; ++type)
			if (PIECE_LETTERS[type] == lower) return type;
		return -1;
	}

	void rebuildOccupancy(Position& pos) {
		pos.color_occupancy[WHITE] = pos.color_occupancy[BLACK] = 0;
		for (int color = WHITE; color <= BLACK; ++color)
			for (int type = PAWN; type <= KING; ++type)
				pos.color_occupancy[color] |= pos.pieces[color][type];
		pos.total_occupancy = pos.color_occupancy[WHITE] | pos.color_occupancy[BLACK];
	}

	//castling bits, see DataTypes.hpp: 0 white long, 1 white short, 2 black long, 3 black short
	constexpr CastlingInfo WHITE_LONG = 1 << 0, WHITE_SHORT = 1 << 1, BLACK_LONG = 1 << 2, BLACK_SHORT = 1 << 3;
}

std::string squareName(Square sq) {
	if (sq >= 64) return "-";
	return std::string{ static_cast<char>('a' + sq % 8), static_cast<char>('1' + sq / 8) };
}

std::string moveToUci(Move move) {
	if (move == 0) return "(none)";
	std::string text = squareName(move & 0x3f) + squareName((move >> 6) & 0x3f);
	if (move & (Move{ 1 } << 14)) {
		const int promo = (move >> 15) & 0x7;
		text += (promo >= KNIGHT && promo <= QUEEN) ? PIECE_LETTERS[promo] : 'q';
	}
	return text;
}

std::optional<Position> parse(const std::string& text) {
	std::istringstream in(text);
	std::string board, side, castling = "-", ep = "-";
	int halfmove = 0, fullmove = 1;
	if (!(in >> board >> side)) return std::nullopt;
	in >> castling >> ep >> halfmove >> fullmove;	//the rest is optional

	Position pos{};
	int rank = 7, file = 0;
	for (char c : board) {
		if (c == '/') {
			if (file != 8) return std::nullopt;
			--rank; file = 0;
		} else if (c >= '1' && c <= '8') {
			file += c - '0';
		} else {
			const int type = pieceFromLetter(c);
			if (type < 0 || file > 7 || rank < 0) return std::nullopt;
			const Color color = std::isupper(static_cast<unsigned char>(c)) ? WHITE : BLACK;
			pos.pieces[color][type] |= Bitboard{ 1 } << (rank * 8 + file);
			++file;
		}
		if (file > 8) return std::nullopt;
	}
	if (rank != 0 || file != 8) return std::nullopt;

	if (side != "w" && side != "b") return std::nullopt;
	pos.side_to_move = side == "w" ? WHITE : BLACK;

	pos.castling_rights = 0;
	for (char c : castling) {
		if (c == 'K') pos.castling_rights |= WHITE_SHORT;
		else if (c == 'Q') pos.castling_rights |= WHITE_LONG;
		else if (c == 'k') pos.castling_rights |= BLACK_SHORT;
		else if (c == 'q') pos.castling_rights |= BLACK_LONG;
	}

	pos.ep_square = NO_SQUARE;
	if (ep.size() == 2 && ep[0] >= 'a' && ep[0] <= 'h' && ep[1] >= '1' && ep[1] <= '8')
		pos.ep_square = static_cast<Square>((ep[1] - '1') * 8 + (ep[0] - 'a'));

	pos.reversible_halfmove_clock = static_cast<Clock>(halfmove);
	pos.fullmove_counter = static_cast<Clock>(fullmove);
	rebuildOccupancy(pos);
	return pos;
}

std::string build(const Position& pos) {
	std::string out;
	for (int rank = 7; rank >= 0; --rank) {
		int empty = 0;
		for (int file = 0; file < 8; ++file) {
			const Bitboard bit = Bitboard{ 1 } << (rank * 8 + file);
			char letter = 0;
			for (int color = WHITE; color <= BLACK && !letter; ++color)
				for (int type = PAWN; type <= KING; ++type)
					if (pos.pieces[color][type] & bit) {
						letter = PIECE_LETTERS[type];
						if (color == WHITE) letter = static_cast<char>(std::toupper(letter));
						break;
					}
			if (!letter) { ++empty; continue; }
			if (empty) { out += static_cast<char>('0' + empty); empty = 0; }
			out += letter;
		}
		if (empty) out += static_cast<char>('0' + empty);
		if (rank) out += '/';
	}
	out += pos.side_to_move == WHITE ? " w " : " b ";
	std::string castling;
	if (pos.castling_rights & WHITE_SHORT) castling += 'K';
	if (pos.castling_rights & WHITE_LONG) castling += 'Q';
	if (pos.castling_rights & BLACK_SHORT) castling += 'k';
	if (pos.castling_rights & BLACK_LONG) castling += 'q';
	out += castling.empty() ? "-" : castling;
	out += " " + squareName(pos.ep_square);
	out += " " + std::to_string(pos.reversible_halfmove_clock) + " " + std::to_string(pos.fullmove_counter);
	return out;
}

Position mirror(const Position& pos) {
	const auto flip = [](Bitboard bb) {	//rank 1 <-> rank 8
		Bitboard out = 0;
		for (int rank = 0; rank < 8; ++rank)
			out |= ((bb >> (rank * 8)) & 0xFF) << ((7 - rank) * 8);
		return out;
	};
	Position out = pos;
	for (int color = WHITE; color <= BLACK; ++color)
		for (int type = PAWN; type <= KING; ++type)
			out.pieces[!static_cast<Color>(color)][type] = flip(pos.pieces[color][type]);
	out.side_to_move = !pos.side_to_move;
	out.castling_rights = static_cast<CastlingInfo>(((pos.castling_rights & 0b0011) << 2) | ((pos.castling_rights & 0b1100) >> 2));
	out.ep_square = pos.ep_square == NO_SQUARE ? NO_SQUARE : static_cast<Square>(pos.ep_square ^ 56);
	rebuildOccupancy(out);
	return out;
}

} // !namespace fen
