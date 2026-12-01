#include "PrincipleFunctions.hpp"

#include "DataTypes.hpp"
#include "EngineTypes.hpp"
#include "PrincipleHelpers.hpp"

namespace {
	using namespace ph;

	Bitboard outposts(const Position& pos, Color c, const AttackInfo& ai) {
		const Bitboard zone = relative(c, rankBB(3) | rankBB(4) | rankBB(5));
		return zone & ai.by[c][PAWN] & ~attackSpan(!c, pos.pieces[!c][PAWN]);
	}
}


namespace principles {
	//Idea: pawn-defended squares on ranks 4-6 outside every enemy pawn attack span, knights best
	float outpostSquares(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		const AttackInfo& ai = attackInfo(pos);

		return symmetric(pos, [&](Color c) {
			const Bitboard o = outposts(pos, c, ai);
			return 35.0f * popCount(o & pos.pieces[c][KNIGHT])
				+ 15.0f * popCount(o & pos.pieces[c][BISHOP])
				+ 10.0f * popCount(o & ai.by[c][KNIGHT] & ~pos.color_occupancy[c]);
		});
	}

	//Idea: knights with <= 2 safe squares are stuck, softened if an outpost is 2 jumps away
	float knightReroutes(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		const AttackInfo& ai = attackInfo(pos);

		return symmetric(pos, [&](Color c) {
			const Bitboard o = outposts(pos, c, ai);
			Bitboard knights = pos.pieces[c][KNIGHT];
			float score = 0.0f;

			while(knights) {
				const Bitboard safe = getKnightAttacks(popLsb(knights)) & ~pos.color_occupancy[c] & ~ai.by[!c][PAWN];
				const int mobility = popCount(safe);
				if(mobility > 2) continue;
				score -= 30.0f - 10.0f * mobility;

				Bitboard reach = 0, non_const_safe = safe;
				while(non_const_safe) reach |= getKnightAttacks(popLsb(non_const_safe));
				if(reach & o) score += 10.0f;
			}
			return score;
		});
	}

	//Idea: queen + bishop on a free diagonal, more if the x-rayed line hits the enemy king zone
	float bishopQueenBatteries(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		const AttackInfo& ai = attackInfo(pos);

		return symmetric(pos, [&](Color c) {
			const Bitboard occ = pos.total_occupancy;
			Bitboard queens = pos.pieces[c][QUEEN];
			float score = 0.0f;

			while(queens) {
				const Square q = popLsb(queens);
				Bitboard bishops = pos.pieces[c][BISHOP] & LINES.diag[q];
				while(bishops) {
					const Square b = popLsb(bishops);
					if(between(b, q) & occ) continue;
					score += 25.0f;
					const Bitboard line = getBishopAttacks(b, 0, occ & ~bb(q)) | getBishopAttacks(q, 0, occ & ~bb(b));
					if(line & ai.kingZone[!c]) score += 35.0f;
					else if(line & pos.color_occupancy[!c]) score += 10.0f;
				}
			}
			return score;
		});
	}

	//Idea: exactly one enemy piece between our slider and their K/Q/R, absolute pins count more
	float createPins(const EvalContext& ctx) {
		const Position& pos = ctx.pos;

		return symmetric(pos, [&](Color c) {
			const Square enemy_king = kingSquare(pos, !c);
			const Bitboard targets = pos.pieces[!c][KING] | pos.pieces[!c][QUEEN] | pos.pieces[!c][ROOK];
			float score = 0.0f;

			forEachPin(pos, c, targets, [&](Square sniper, Square pinned, Square target) {
				if(!(pos.color_occupancy[!c] & bb(pinned))) return;
				const bool absolute = target == enemy_king;
				const int target_value = PIECE_VALUE[pieceTypeAt(pos, !c, target)];
				if(!absolute && PIECE_VALUE[pieceTypeAt(pos, c, sniper)] >= target_value) return;
				if(!absolute && PIECE_VALUE[pieceTypeAt(pos, !c, pinned)] >= target_value) return;
				score += absolute ? 35.0f : 20.0f;
			});
			return score;
		});
	}

	//Idea: flat bonus per rook on a file without any pawns
	float rooksOnOpenFiles(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		const Bitboard open_files = ~fileFill(pos.pieces[WHITE][PAWN] | pos.pieces[BLACK][PAWN]);

		return symmetric(pos, [&](Color c) {
			return 35.0f * popCount(pos.pieces[c][ROOK] & open_files);
		});
	}

	//Idea: rook on a file with exactly one (enemy) pawn, x-ray through it onto K/Q
	float rooksOnSemiOpenFiles(const EvalContext& ctx) {
		const Position& pos = ctx.pos;

		return symmetric(pos, [&](Color c) {
			Bitboard rooks = pos.pieces[c][ROOK] & ~fileFill(pos.pieces[c][PAWN]);
			float score = 0.0f;

			while(rooks) {
				const Square r = popLsb(rooks);
				const Bitboard file = fileBB(fileOf(r));
				const Bitboard enemy_pawn = file & pos.pieces[!c][PAWN];
				if(popCount(enemy_pawn) != 1) continue;
				score += 10.0f;

				const Bitboard victims = file & (pos.pieces[!c][KING] | pos.pieces[!c][QUEEN]);
				const Bitboard xray = getRookAttacks(r, 0, pos.total_occupancy & ~enemy_pawn) & file;
				if(xray & victims) score += 30.0f;
				else if(victims) score += 15.0f;
			}
			return score;
		});
	}
}
