#ifndef ATTACKTABLES
#define ATTACKTABLES

#include "DataTypes.hpp"
#include "Bitboard.hpp"
#include "MagicBitboards.hpp"

void initAttackTables();

//in the header so the lookups can be inlined, see MagicBitboards.hpp
namespace attack_tables {
	extern Bitboard pawn_attacks[2][64];
	extern Bitboard knight_attacks[64];
	extern Bitboard king_attacks[64];
}

inline Bitboard getPawnAttacks(Color color, Square sq) {
	return attack_tables::pawn_attacks[color][sq];
}

inline Bitboard getKnightAttacks(Square sq) {
	return attack_tables::knight_attacks[sq];
}

inline Bitboard getKingAttacks(Square sq) {
	return attack_tables::king_attacks[sq];
}

inline Bitboard getBishopAttacks(Square sq, Bitboard own_occupancy, Bitboard enemy_occupancy) {
	return getBishopAttacksMagic(sq, own_occupancy, enemy_occupancy);
}

inline Bitboard getRookAttacks(Square sq, Bitboard own_occupancy, Bitboard enemy_occupancy) {
	return getRookAttacksMagic(sq, own_occupancy, enemy_occupancy);
}

inline Bitboard getQueenAttacks(Square sq, Bitboard own_occupancy, Bitboard enemy_occupancy) {
	return getBishopAttacks(sq, own_occupancy, enemy_occupancy) | getRookAttacks(sq, own_occupancy, enemy_occupancy);
}

//attacks of any piece type, own pieces included (= squares the piece controls)
inline Bitboard getPieceAttacks(PieceType type, Color color, Square sq, Bitboard occupancy) {
	switch (type) {
	case PAWN:		return getPawnAttacks(color, sq);
	case KNIGHT:	return getKnightAttacks(sq);
	case BISHOP:	return getBishopAttacks(sq, 0, occupancy);
	case ROOK:		return getRookAttacks(sq, 0, occupancy);
	case QUEEN:		return getQueenAttacks(sq, 0, occupancy);
	case KING:		return getKingAttacks(sq);
	default:		return 0;
	}
}

//attacks of all given pawns at once
inline Bitboard getAllPawnAttacks(Color color, Bitboard pawns) {
	return BB::sideways(BB::forward(color, pawns));
}

//squares strictly between a and b, 0 if they don't share a file, rank or diagonal
Bitboard getSquaresBetween(Square a, Square b);

#endif
