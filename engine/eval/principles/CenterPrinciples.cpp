#include "PrincipleFunctions.hpp"

#include "DataTypes.hpp"
#include "EngineTypes.hpp"
#include "PrincipleHelpers.hpp"

namespace {
	using namespace ph;
}


namespace principles {
	//Idea: weighted control + occupation of d4/e4/d5/e5, less for the c3-f6 ring
	float contestTheCenter(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		const AttackInfo& ai = attackInfo(pos);

		return symmetric(pos, [&](Color c) {
			return 6.0f * popCount(ai.all[c] & CENTER)
				+ 4.0f * popCount(ai.twice[c] & CENTER)
				+ 2.0f * popCount(ai.all[c] & EXT_CENTER & ~CENTER)
				+ 8.0f * popCount(pos.pieces[c][PAWN] & CENTER)
				+ 3.0f * popCount(ai.by[c][PAWN] & CENTER);
		});
	}

	//Idea: enemy pieces on ranks 3-6 hit by our pawns now, or after one safe pawn push
	float kickOutPieces(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		const AttackInfo& ai = attackInfo(pos);

		return symmetric(pos, [&](Color c) {
			const Bitboard empty = ~pos.total_occupancy;
			const Bitboard targets = (pos.pieces[!c][KNIGHT] | pos.pieces[!c][BISHOP] | pos.pieces[!c][ROOK] | pos.pieces[!c][QUEEN])
				& relative(c, rankBB(2) | rankBB(3) | rankBB(4) | rankBB(5));
			const Bitboard single_push = forward(c, pos.pieces[c][PAWN]) & empty;
			const Bitboard double_push = forward(c, single_push & relative(c, rankBB(2))) & empty;
			const Bitboard safe = ~ai.by[!c][PAWN] & (~ai.all[!c] | ai.all[c]);
			const Bitboard pushes = (single_push | double_push) & safe;

			const Bitboard kicked_now = ai.by[c][PAWN] & targets;
			const Bitboard kickable = pawnAttacks(c, pushes) & targets & ~kicked_now;
			return 25.0f * popCount(kicked_now) + 12.0f * popCount(kickable);
		});
	}

	//Idea: pawn control of squares the enemy pieces want + safe squares behind our central pawns
	float takePawnSpace(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		const AttackInfo& ai = attackInfo(pos);

		return symmetric(pos, [&](Color c) {
			const Bitboard enemy_piece_reach = ai.by[!c][KNIGHT] | ai.by[!c][BISHOP] | ai.by[!c][ROOK] | ai.by[!c][QUEEN];
			const Bitboard denied = ai.by[c][PAWN] & enemy_piece_reach
				& relative(c, rankBB(2) | rankBB(3) | rankBB(4) | rankBB(5));
			const Bitboard behind = rearSpan(c, pos.pieces[c][PAWN]) & CENTER_FILES
				& relative(c, rankBB(1) | rankBB(2) | rankBB(3)) & ~ai.by[!c][PAWN];
			return 6.0f * popCount(denied) + 2.0f * popCount(behind);
		});
	}

	//Idea: c4 + d4 duo, more with a short king, punish Nc3 blocking the c-pawn after d4
	float cAndDPawnsTogether(const EvalContext& ctx) {
		const Position& pos = ctx.pos;

		return symmetric(pos, [&](Color c) {
			const Bitboard pawns = pos.pieces[c][PAWN];
			const bool d_pushed = pawns & relative(c, bb(D4) | bb(D5));
			const bool c_pushed = pawns & relative(c, bb(C4) | bb(C5));
			float score = 0.0f;

			if(d_pushed && c_pushed) {
				score += 40.0f;
				const bool short_side = (pos.pieces[c][KING] & relative(c, bb(G1) | bb(H1)))
					|| (castlingRightsOf(pos, c) & 0b10);
				if(short_side) score += 20.0f;
			}
			if(d_pushed && (pawns & relative(c, bb(C2))) && (pos.pieces[c][KNIGHT] & relative(c, bb(C3))))
				score -= 30.0f;
			return score;
		});
	}
}
