#include "PrincipleFunctions.hpp"

#include "DataTypes.hpp"
#include "EngineTypes.hpp"
#include "PrincipleHelpers.hpp"

namespace {
	using namespace ph;
	constexpr int START_NON_PAWN_MATERIAL = 62;

	constexpr int SIMPLE_VALUE[6] = { 1, 3, 3, 5, 9, 0 };
	int material(const Position& pos, Color c) {
		int m = 0;
		for(int t = PAWN; t <= QUEEN; ++t) m += SIMPLE_VALUE[t] * popCount(pos.pieces[c][t]);
		return m;
	}
	int nonPawnMaterial(const Position& pos) {
		return material(pos, WHITE) + material(pos, BLACK)
			- popCount(pos.pieces[WHITE][PAWN] | pos.pieces[BLACK][PAWN]);
	}

	Bitboard pawnKickable(const Position& pos, const AttackInfo& ai, Color c) {
		const Color e = !c;
		const Bitboard empty = ~pos.total_occupancy;
		const Bitboard single_push = forward(e, pos.pieces[e][PAWN]) & empty;
		const Bitboard double_push = forward(e, single_push & relative(e, rankBB(2))) & empty;
		return ai.by[e][PAWN] | pawnAttacks(e, single_push | double_push);
	}
}


namespace principles {
	//Idea: a material lead counts more the fewer pieces are left, so search prefers trades when ahead
	float tradeWhenUpMaterial(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		const Color us = pos.side_to_move;

		const int diff = material(pos, us) - material(pos, !us);
		if(diff == 0) return 0.0f;

		const float traded = 1.0f - std::min(START_NON_PAWN_MATERIAL, nonPawnMaterial(pos)) / float(START_NON_PAWN_MATERIAL);
		const float lead = std::min(5, std::abs(diff)) / 5.0f;
		return clampCp((diff > 0 ? 100.0f : -100.0f) * lead * traded);
	}

	//Idea: no queens -> king towards the center and towards the nearest pawn
	float activateKingWithoutQueens(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		if(pos.pieces[WHITE][QUEEN] | pos.pieces[BLACK][QUEEN]) return 0.0f;

		const Bitboard all_pawns = pos.pieces[WHITE][PAWN] | pos.pieces[BLACK][PAWN];

		return symmetric(pos, [&](Color c) {
			const Square k = kingSquare(pos, c);
			int nearest = 7;
			Bitboard pawns = all_pawns;
			while(pawns) nearest = std::min(nearest, chebyshev(k, popLsb(pawns)));
			return 8.0f * (6 - centerDistance(k)) + 5.0f * (7 - nearest);
		});
	}

	//Idea: king on its back rank, scaled by how close we are to a pawn ending
	float kingOffBackRank(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		const float endgameness = (24 - gamePhase(pos)) / 24.0f;

		return symmetric(pos, [&](Color c) {
			return relRank(c, kingSquare(pos, c)) == 0 ? -50.0f * endgameness : 0.0f;
		});
	}

	//Idea: flat bonus per passed pawn + smaller one for candidates (helpers >= sentries)
	float createPassedPawns(const EvalContext& ctx) {
		const Position& pos = ctx.pos;

		return symmetric(pos, [&](Color c) {
			const Bitboard passed = passedPawns(pos, c);
			Bitboard candidates = pos.pieces[c][PAWN] & ~passed & ~rearSpan(c, pos.pieces[!c][PAWN]);
			float score = 25.0f * popCount(passed);

			while(candidates) {
				const Square sq = popLsb(candidates);
				const Bitboard sentries = attackSpan(c, bb(sq)) & pos.pieces[!c][PAWN];
				const Bitboard helpers = adjacentFiles(bb(sq)) & ~frontSpan(c, rankBB(rankOf(sq))) & pos.pieces[c][PAWN];
				if(popCount(helpers) >= popCount(sentries)) score += 10.0f;
			}
			return score;
		});
	}

	//Idea: rank table per passed pawn + free and unattacked stop square
	float pushPassedPawns(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		const AttackInfo& ai = attackInfo(pos);

		return symmetric(pos, [&](Color c) {
			constexpr float RANK_BONUS[8] = { 0, 0, 5, 10, 20, 35, 55, 0 };
			Bitboard passed = passedPawns(pos, c);
			float score = 0.0f;

			while(passed) {
				const Square sq = popLsb(passed);
				const Bitboard stop = forward(c, bb(sq));
				score += RANK_BONUS[relRank(c, sq)];
				if(!(stop & pos.total_occupancy)) score += 5.0f;
				if(!(stop & ai.all[!c])) score += 5.0f;
			}
			return score;
		});
	}

	//Idea: rook in the rear span of a passed pawn (ours or theirs) with nothing in between
	float rooksBehindPassedPawns(const EvalContext& ctx) {
		const Position& pos = ctx.pos;

		return symmetric(pos, [&](Color c) {
			const Bitboard own = passedPawns(pos, c);
			const Bitboard enemy = passedPawns(pos, !c);
			Bitboard rooks = pos.pieces[c][ROOK];
			float score = 0.0f;

			while(rooks) {
				const Square r = popLsb(rooks);
				Bitboard pawns = fileBB(fileOf(r)) & (own | enemy);
				while(pawns) {
					const Square p = popLsb(pawns);
					const bool ours = own & bb(p);
					if(!(rearSpan(ours ? c : !c, bb(p)) & bb(r))) continue;
					if(between(r, p) & pos.total_occupancy) continue;
					score += ours ? 30.0f : 20.0f;
				}
			}
			return score;
		});
	}

	//Idea: our piece on the stop square of an enemy passer, halved if one pawn move kicks it
	float blockadeSquares(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		const AttackInfo& ai = attackInfo(pos);

		return symmetric(pos, [&](Color c) {
			constexpr float VALUE[6] = { 0, 40, 30, 10, 10, 30 };
			const Bitboard kickable = pawnKickable(pos, ai, c);
			Bitboard blockers = forward(!c, passedPawns(pos, !c)) & pos.color_occupancy[c];
			float score = 0.0f;

			while(blockers) {
				const Square sq = popLsb(blockers);
				const float v = VALUE[pieceTypeAt(pos, c, sq)];
				score += (kickable & bb(sq)) ? v / 2 : v;
			}
			return score;
		});
	}

	//Idea: unkickable bishop blockade, full if no knight hits it now or after one knight move
	float bishopBlockadeSquares(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		const AttackInfo& ai = attackInfo(pos);

		return symmetric(pos, [&](Color c) {
			const Bitboard knight_reach = ai.by[!c][KNIGHT] & ~pos.color_occupancy[!c];
			Bitboard blockers = forward(!c, passedPawns(pos, !c)) & pos.pieces[c][BISHOP] & ~pawnKickable(pos, ai, c);
			float score = 0.0f;

			while(blockers) {
				const Square sq = popLsb(blockers);
				if(ai.by[!c][KNIGHT] & bb(sq)) continue;
				score += (getKnightAttacks(sq) & knight_reach) ? 25.0f : 50.0f;
			}
			return score;
		});
	}

	//Idea: vs a lone enemy bishop, runners heading for a promotion square of the other color, double if the bishop is bad
	float pushBadBishopPawns(const EvalContext& ctx) {
		const Position& pos = ctx.pos;

		return symmetric(pos, [&](Color c) {
			const Bitboard enemy_bishops = pos.pieces[!c][BISHOP];
			if(popCount(enemy_bishops) != 1) return 0.0f;

			const Bitboard bishop_color = (enemy_bishops & LIGHT_SQUARES) ? LIGHT_SQUARES : ~LIGHT_SQUARES;
			const Bitboard enemy_pawns = pos.pieces[!c][PAWN];
			const bool bad = enemy_pawns && 2 * popCount(enemy_pawns & bishop_color) >= popCount(enemy_pawns);
			const float factor = bad ? 2.0f : 1.0f;
			Bitboard runners = pos.pieces[c][PAWN] & ~rearSpan(c, enemy_pawns);
			float score = 0.0f;

			while(runners) {
				const Square sq = popLsb(runners);
				const Bitboard promotion_sq = relative(c, rankBB(7)) & fileBB(fileOf(sq));
				if(promotion_sq & bishop_color) continue;
				score += factor * (2.0f + 2.0f * relRank(c, sq));
			}
			return score;
		});
	}
}
