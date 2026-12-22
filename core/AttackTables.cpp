#include "AttackTables.hpp"

#include "DataTypes.hpp"
#include "Bitboard.hpp"

#include "DebugTestStuff.hpp"

namespace {
	//lookup tables for piece attacks
	Bitboard pawn_attacks[2][64]{};
	Bitboard knight_attacks[64]{};
	Bitboard king_attacks[64]{};

	Bitboard bishop_rays[64]{};
	Bitboard rook_rays[64]{};
	Bitboard queen_rays[64]{};

	//TODO: Magic Bitboards for sliding pieces
}

void initPawnAttacks() {
	for (Square sq = 0; sq < 64; ++sq) {
		if (sq / 8 != 7) { //not on the last rank: shift would leave the bitboard
			if (sq % 8 != 0) { //not on left edge: add left attack
				pawn_attacks[WHITE][sq] |= BB::oneSquareBB(sq + 7);
			}
			if (sq % 8 != 7) { //not on right edge: add right attack
				pawn_attacks[WHITE][sq] |= BB::oneSquareBB(sq + 9);
			}
		}
		if (sq / 8 != 0) { //not on the first rank: same for black
			if (sq % 8 != 0) { //not on left edge: add left attack
				pawn_attacks[BLACK][sq] |= BB::oneSquareBB(sq - 9);
			}
			if (sq % 8 != 7) { //not on right edge: add right attack
				pawn_attacks[BLACK][sq] |= BB::oneSquareBB(sq - 7);
			}
		}
	}	
}

void initKnightAttacks() {
	for (Square sq = 0; sq < 64; ++sq) {
		if (sq % 8 > 0) {
			if (sq / 8 > 1) {
				knight_attacks[sq] |= BB::oneSquareBB(sq - 17);
			}
			if (sq / 8 < 6) {
				knight_attacks[sq] |= BB::oneSquareBB(sq + 15);
			}
		}
		if (sq % 8 > 1) {
			if (sq / 8 > 0) {
				knight_attacks[sq] |= BB::oneSquareBB(sq - 10);
			}
			if (sq / 8 < 7) {
				knight_attacks[sq] |= BB::oneSquareBB(sq + 6);
			}
		}

		if(sq % 8 < 7) {
			if (sq / 8 > 1) {
				knight_attacks[sq] |= BB::oneSquareBB(sq - 15);
			}
			if (sq / 8 < 6) {
				knight_attacks[sq] |= BB::oneSquareBB(sq + 17);
			}
		}
		if (sq % 8 < 6) {
			if (sq / 8 > 0) {
				knight_attacks[sq] |= BB::oneSquareBB(sq - 6);
			}
			if (sq / 8 < 7) {
				knight_attacks[sq] |= BB::oneSquareBB(sq + 10);
			}
		}
	}
}

void initKingAttacks() {
	for (Square sq = 0; sq < 64; ++sq) {
		if (sq % 8 > 0) {
			king_attacks[sq] |= BB::oneSquareBB(sq - 1);
			if (sq / 8 > 0) {
				king_attacks[sq] |= BB::oneSquareBB(sq - 9);
			}
			if (sq / 8 < 7) {
				king_attacks[sq] |= BB::oneSquareBB(sq + 7);
			}
		}
		if (sq % 8 < 7) {
			king_attacks[sq] |= BB::oneSquareBB(sq + 1);
			if (sq / 8 > 0) {
				king_attacks[sq] |= BB::oneSquareBB(sq - 7);
			}
			if (sq / 8 < 7) {
				king_attacks[sq] |= BB::oneSquareBB(sq + 9);
			}
		}
		if (sq / 8 > 0) {
			king_attacks[sq] |= BB::oneSquareBB(sq - 8);
		}
		if (sq / 8 < 7) {
			king_attacks[sq] |= BB::oneSquareBB(sq + 8);
		}
	}
}

void initBishopRays() {
	for(Square sq = 0; sq < 64; ++sq) {
		bishop_rays[sq] = BB::getDiagonalMask(sq);
	}
}

void initRookRays() {
	for (Square sq = 0; sq < 64; ++sq) {
		rook_rays[sq] = BB::getFileRankMask(sq);
	}
}

void initQueenRays() {
	for (Square sq = 0; sq < 64; ++sq) {
		queen_rays[sq] = BB::getDiagonalMask(sq) | BB::getFileRankMask(sq);
	}
}


void initAttackTables() {
	initPawnAttacks();
	initKnightAttacks();
	initKingAttacks();

	initBishopRays();
	initRookRays();
	initQueenRays();
}


Bitboard getPawnAttacks(Color color, Square sq) {
	return pawn_attacks[color][sq];
}

Bitboard getKnightAttacks(Square sq) {
	return knight_attacks[sq];
}

Bitboard getKingAttacks(Square sq) {
	return king_attacks[sq];
}

Bitboard getBishopAttacks(Square sq, Bitboard own_occupancy, Bitboard enemy_occupancy) {
	//TODO: magic bitboards
	return getBishopAttacksSlow(sq, own_occupancy, enemy_occupancy);
}

Bitboard getRookAttacks(Square sq, Bitboard own_occupancy, Bitboard enemy_occupancy) {
	//TODO: magic bitboards
	return getRookAttacksSlow(sq, own_occupancy, enemy_occupancy);
}

Bitboard getQueenAttacks(Square sq, Bitboard own_occupancy, Bitboard enemy_occupancy) {
	return getBishopAttacks(sq, own_occupancy, enemy_occupancy) | getRookAttacks(sq, own_occupancy, enemy_occupancy);
}

Bitboard getPieceAttacks(PieceType type, Color color, Square sq, Bitboard occupancy) {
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

Bitboard getAllPawnAttacks(Color color, Bitboard pawns) {
	return BB::sideways(BB::forward(color, pawns));
}

Bitboard getSquaresBetween(Square a, Square b) {
	const Bitboard a_bb = BB::oneSquareBB(a);
	const Bitboard b_bb = BB::oneSquareBB(b);

	//both look at each other: only the squares between them are seen by both
	if (BB::getFileRankMask(a) & b_bb)
		return getRookAttacks(a, 0, b_bb) & getRookAttacks(b, 0, a_bb);
	if (BB::getDiagonalMask(a) & b_bb)
		return getBishopAttacks(a, 0, b_bb) & getBishopAttacks(b, 0, a_bb);
	return 0;
}
