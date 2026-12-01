#include "PrincipleFunctions.hpp"

#include "DataTypes.hpp"
#include "EngineTypes.hpp"
#include "PrincipleHelpers.hpp"

namespace {
	using namespace ph;

	Bitboard influentialDoubled(const Position& pos, Color c) {
		const Bitboard interesting = CENTER | pos.color_occupancy[!c];
		return doubledPawns(pos, c) & pawnAttacks(!c, interesting);
	}
}


namespace principles {
	//Idea: pawns defended by pawns + phalanxes, punish attacked chain bases
	float strongPawnChains(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		const AttackInfo& ai = attackInfo(pos);

		return symmetric(pos, [&](Color c) {
			const Bitboard pawns = pos.pieces[c][PAWN];
			const Bitboard supported = pawns & ai.by[c][PAWN];
			const Bitboard phalanx = pawns & (east(pawns) | west(pawns));
			const Bitboard attacked_bases = chainBases(pos, c) & ai.all[!c];
			return 8.0f * popCount(supported) + 4.0f * popCount(phalanx & ~supported)
				- 12.0f * popCount(attacked_bases);
		});
	}

	//Idea: doubled pawns that hit neither the center nor an enemy unit, worse if isolated
	float avoidUninfluentialDoubledPawns(const EvalContext& ctx) {
		const Position& pos = ctx.pos;

		return symmetric(pos, [&](Color c) {
			const Bitboard weak = doubledPawns(pos, c) & ~influentialDoubled(pos, c);
			return -20.0f * popCount(weak) - 10.0f * popCount(weak & isolatedPawns(pos, c));
		});
	}

	//Idea: doubled pawns that hit the center or enemy units, plus a rook on the file the capture opened
	float allowInfluentialDoubledPawns(const EvalContext& ctx) {
		const Position& pos = ctx.pos;

		return symmetric(pos, [&](Color c) {
			const Bitboard strong = influentialDoubled(pos, c);
			const Bitboard rooks_on_half_open = pos.pieces[c][ROOK] & ~fileFill(pos.pieces[c][PAWN]);
			float score = 15.0f * popCount(strong);
			if(strong && rooks_on_half_open) score += 15.0f;
			return score;
		});
	}

	//Idea: existing levers, pushes that create a lever, and levers that hit a chain base
	float pawnBreaks(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		const AttackInfo& ai = attackInfo(pos);

		return symmetric(pos, [&](Color c) {
			const Bitboard enemy_pawns = pos.pieces[!c][PAWN];
			const Bitboard levers = pos.pieces[c][PAWN] & pawnAttacks(!c, enemy_pawns);
			const Bitboard single_push = forward(c, pos.pieces[c][PAWN]) & ~pos.total_occupancy;
			const Bitboard breaks = single_push & pawnAttacks(!c, enemy_pawns) & (ai.by[c][PAWN] | ~ai.by[!c][PAWN]);
			const Bitboard base_hits = pawnAttacks(c, breaks | levers) & chainBases(pos, !c);
			return 8.0f * popCount(levers) + 12.0f * popCount(breaks) + 10.0f * popCount(base_hits);
		});
	}

	//Idea: attackers vs defenders on every enemy backward pawn (not a/h), bonus for sitting on its stop square
	float attackBackwardsPawns(const EvalContext& ctx) {
		const Position& pos = ctx.pos;

		return symmetric(pos, [&](Color c) {
			Bitboard targets = backwardPawns(pos, !c) & ~(FILE_A | FILE_H);
			float score = 0.0f;

			while(targets) {
				const Square sq = popLsb(targets);
				const int attackers = popCount(attackersToSquare(sq, c, pos));
				const int defenders = popCount(attackersToSquare(sq, !c, pos));
				score += 10.0f * attackers;
				if(attackers > defenders) score += 15.0f;
				if(forward(!c, bb(sq)) & pos.color_occupancy[c]) score += 10.0f;
			}
			return score;
		});
	}

	//Idea: our pieces (knights best) on or controlling the stop squares of enemy isolated pawns
	float blockIsolatedPawns(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		const AttackInfo& ai = attackInfo(pos);

		return symmetric(pos, [&](Color c) {
			const Bitboard stops = forward(!c, isolatedPawns(pos, !c));
			const Bitboard others = pos.pieces[c][BISHOP] | pos.pieces[c][ROOK] | pos.pieces[c][QUEEN] | pos.pieces[c][KING];
			return 30.0f * popCount(stops & pos.pieces[c][KNIGHT])
				+ 20.0f * popCount(stops & others)
				+ 8.0f * popCount(stops & ai.all[c] & ~pos.total_occupancy);
		});
	}

	//Idea: penalty per half-open / open file on and next to the king's file
	float keepKingFilesClosed(const EvalContext& ctx) {
		const Position& pos = ctx.pos;

		return symmetric(pos, [&](Color c) {
			const int king_file = fileOf(kingSquare(pos, c));
			float score = 0.0f;

			for(int f = std::max(0, king_file - 1); f <= std::min(7, king_file + 1); ++f) {
				const Bitboard file = fileBB(f);
				if(file & pos.pieces[c][PAWN]) continue;
				score -= 20.0f;
				if(!(file & pos.pieces[!c][PAWN])) score -= 15.0f;
			}
			return score;
		});
	}

	//Idea: castled back-rank king without a safe forward square is bad, a luft made by one shield pawn push is good
	float createKingLuft(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		const AttackInfo& ai = attackInfo(pos);

		return symmetric(pos, [&](Color c) {
			const Square k = kingSquare(pos, c);
			if(relRank(c, k) != 0 || (fileOf(k) > 2 && fileOf(k) < 5)) return 0.0f;

			const Bitboard forward_squares = getKingAttacks(k) & ~relative(c, RANK_1);
			const Bitboard escapes = forward_squares & ~pos.color_occupancy[c] & ~ai.all[!c];
			const bool heavies = pos.pieces[!c][ROOK] | pos.pieces[!c][QUEEN];

			if(!escapes) {
				const bool pawn_wall = (forward_squares & pos.pieces[c][PAWN]) == forward_squares;
				if(pawn_wall) return heavies ? -60.0f : -25.0f;
				return heavies ? -30.0f : -10.0f;
			}
			return (forward(c, forward_squares) & pos.pieces[c][PAWN]) ? 20.0f : 0.0f;
		});
	}
}
