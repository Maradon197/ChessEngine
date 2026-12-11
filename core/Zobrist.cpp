#include "Zobrist.hpp"

#include <bit>

namespace Zobrist {
	Key computeKeyFromScratch(const Position& pos) {
		Key key = 0;

		for (int color = WHITE; color <= BLACK; ++color)
			for (int type = PAWN; type <= KING; ++type) {
				Bitboard remaining = pos.pieces[color][type];
				while (remaining) {
					const Square sq = static_cast<Square>(std::countr_zero(remaining));
					key ^= pieceSquare[color][type][sq];
					remaining &= remaining - 1;     //clear the lowest set bit == the square just hashed
				}
			}

		key ^= castling[pos.castling_rights & 0xF];

		if (pos.ep_square != NO_SQUARE)
			key ^= epFile[pos.ep_square & 7];

		if (pos.side_to_move == BLACK)
			key ^= sideToMove;

		return key;
	}
}//!namespace Zobrist
