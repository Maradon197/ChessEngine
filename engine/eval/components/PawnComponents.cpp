#include "ComponentFunctions.hpp"

#include <algorithm>
#include <array>

#include "DataTypes.hpp"
#include "Bitboard.hpp"
#include "AttackTables.hpp"
#include "AttackDetector.hpp"
#include "EngineTypes.hpp"
#include "ComponentHelpers.hpp"


namespace {
	//all pawns that share a file with another own pawn
	Bitboard doubledPawns(const Position& pos, Color c) {
		const Bitboard pawns = pos.pieces[c][PAWN];
		return pawns & (BB::frontSpan(c, pawns) | BB::rearSpan(c, pawns));
	}

	//groups of neighbouring files with own pawns
	int countPawnIslands(const Position& pos, Color c) {
		const Bitboard files = BB::fileFill(pos.pieces[c][PAWN]) & BB::rankBB(0);
		return BB::popCount(files & ~BB::east(files));	//every island has exactly one leftmost file
	}

	//c4 + d4 or further up the board, side by side
	Bitboard cAndDPhalanx(const Position& pos, Color c) {
		const Bitboard pawns = pos.pieces[c][PAWN] & ~ch::relative(c, BB::rankBB(0) | BB::rankBB(1) | BB::rankBB(2));
		const Bitboard d_pawns = pawns & BB::fileBB(3) & BB::east(pawns & BB::fileBB(2));
		return d_pawns | BB::west(d_pawns);
	}

	Bitboard weakPawns(const Position& pos, Color c) {
		return ch::isolatedPawns(pos, c) | ch::backwardPawns(pos, c);
	}

	//Calls f(from, to) for every push to an empty, defended square that attacks an enemy pawn from there
	template <typename F>
	void forEachPawnBreak(const Position& pos, Color c, F&& f) {
		const Bitboard empty = ~pos.total_occupancy;
		Bitboard pawns = pos.pieces[c][PAWN];
		while (pawns) {
			const Square from = BB::popLSB(pawns);
			const Bitboard from_bb = BB::oneSquareBB(from);
			Bitboard pushes = BB::forward(c, from_bb) & empty;
			if (ch::relRank(c, from) == 1) pushes |= BB::forward(c, pushes) & empty;
			while (pushes) {
				const Square to = BB::popLSB(pushes);
				if (!(getPawnAttacks(c, to) & pos.pieces[!c][PAWN])) continue;
				//a rook or queen behind the pawn defends it too, once it moved
				const bool defended = isSquareAttacked(to, c, pos)
					|| (getRookAttacks(to, 0, pos.total_occupancy & ~from_bb) & (pos.pieces[c][ROOK] | pos.pieces[c][QUEEN]));
				if (defended) f(from, to);
			}
		}
	}

	//enemy pawns attacked by a c pawn with more attackers than defenders in total
	Bitboard leveredPawns(const Position& pos, Color c) {
		Bitboard result = 0;
		Bitboard targets = pos.pieces[!c][PAWN] & getAllPawnAttacks(c, pos.pieces[c][PAWN]);
		while (targets) {
			const Square sq = BB::popLSB(targets);
			if (BB::popCount(attackersToSquare(sq, c, pos)) > BB::popCount(attackersToSquare(sq, !c, pos)))
				BB::addSquare(result, sq);
		}
		return result;
	}

	//enemy pawns that could still take this pawn on its way to promotion
	Bitboard sentries(const Position& pos, Color c, Square pawn) {
		return ch::pawnAttackSpan(c, BB::oneSquareBB(pawn)) & pos.pieces[!c][PAWN];
	}

	//not passed yet, but no pawn in front of it and fewer sentries than pawns that march along (itself included)
	Bitboard passCandidates(const Position& pos, Color c) {
		const Bitboard own = pos.pieces[c][PAWN];
		const Bitboard blocked = BB::rearSpan(c, own | pos.pieces[!c][PAWN]);
		Bitboard result = 0;
		Bitboard pawns = own & ~blocked & ~ch::passedPawns(pos, c);
		while (pawns) {
			const Square sq = BB::popLSB(pawns);
			const Bitboard bb = BB::oneSquareBB(sq);
			const Bitboard helpers = own & BB::sideways(BB::fileFill(bb)) & ~ch::pawnAttackSpan(c, bb);
			if (BB::popCount(sentries(pos, c, sq)) < BB::popCount(helpers | bb)) BB::addSquare(result, sq);
		}
		return result;
	}

	//what stands in front of this passed pawn. An enemy piece directly in front counts as blockade instead
	Bitboard pathBlockers(const Position& pos, Color c, Square pawn) {
		const Bitboard bb = BB::oneSquareBB(pawn);
		return BB::frontSpan(c, bb) & pos.total_occupancy & ~(BB::forward(c, bb) & pos.color_occupancy[!c]);
	}

	//Calls f(rook, pawn) for every c rook with a free view on a passed pawn of any color from behind
	template <typename F>
	void forEachRookBehindPassedPawn(const Position& pos, Color c, F&& f) {
		for (const Color pawn_color : { WHITE, BLACK }) {
			Bitboard passed = ch::passedPawns(pos, pawn_color);
			while (passed) {
				const Square pawn = BB::popLSB(passed);
				Bitboard rooks = getRookAttacks(pawn, 0, pos.total_occupancy)
					& BB::rearSpan(pawn_color, BB::oneSquareBB(pawn)) & pos.pieces[c][ROOK];
				while (rooks) f(BB::popLSB(rooks), pawn);
			}
		}
	}

	//c's passed pawns with a promotion square that the enemy's only bishop can never control
	Bitboard passedPawnsBishopCantStop(const Position& pos, Color c) {
		const Bitboard bishop = pos.pieces[!c][BISHOP];
		if (BB::popCount(bishop) != 1) return 0;
		const Bitboard bishop_color = bishop & BB::LIGHT_SQUARES ? BB::LIGHT_SQUARES : ~BB::LIGHT_SQUARES;
		const Bitboard promotion_squares = ch::relative(c, BB::rankBB(7)) & ~bishop_color;
		return ch::passedPawns(pos, c) & BB::fileFill(promotion_squares);
	}
}

namespace components {
	//Pawn structure
	//@return: +15 per pawn defended by another pawn
	float pawnChainsScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return 15.0f * BB::popCount(ctx.pos.pieces[c][PAWN] & getAllPawnAttacks(c, ctx.pos.pieces[c][PAWN]));
		});
	}

	//@return: the pawns that defend another pawn or are defended by one
	EvidenceBitboards pawnChainsEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return ch::chainPawns(ctx.pos, c);
		});
	}

	//@return: pawns defended by another pawn
	RawValues pawnChainsRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(BB::popCount(ctx.pos.pieces[c][PAWN] & getAllPawnAttacks(c, ctx.pos.pieces[c][PAWN]))) };
		});
	}

	//@return: -33 per pawn that has another own pawn in front of it on its file
	float doubledPawnsScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return -33.0f * BB::popCount(ctx.pos.pieces[c][PAWN] & BB::rearSpan(c, ctx.pos.pieces[c][PAWN]));
		});
	}

	//@return: all pawns sharing a file with another own pawn
	EvidenceBitboards doubledPawnsEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return doubledPawns(ctx.pos, c);
		});
	}

	//@return: pawns with another own pawn in front of them
	RawValues doubledPawnsRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(BB::popCount(ctx.pos.pieces[c][PAWN] & BB::rearSpan(c, ctx.pos.pieces[c][PAWN]))) };
		});
	}

	//@return: -25 per pawn without own pawns on the neighbour files
	float isolatedPawnsScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return -25.0f * BB::popCount(ch::isolatedPawns(ctx.pos, c));
		});
	}

	//@return: the isolated pawns
	EvidenceBitboards isolatedPawnsEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return ch::isolatedPawns(ctx.pos, c);
		});
	}

	//@return: isolated pawns
	RawValues isolatedPawnsRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(BB::popCount(ch::isolatedPawns(ctx.pos, c))) };
		});
	}

	//@return: -33 per pawn (no a/h-pawn) whose neighbours are all ahead and whose next square is guarded by an enemy pawn
	float backwardsPawnsScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return -33.0f * BB::popCount(ch::backwardPawns(ctx.pos, c));
		});
	}

	//@return: the backwards pawns
	EvidenceBitboards backwardsPawnsEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return ch::backwardPawns(ctx.pos, c);
		});
	}

	//@return: backwards pawns
	RawValues backwardsPawnsRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(BB::popCount(ch::backwardPawns(ctx.pos, c))) };
		});
	}

	//@return: -33 per pawn island after the first one
	float pawnIslandsScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return -33.0f * std::max(0, countPawnIslands(ctx.pos, c) - 1);
		});
	}

	//@return: all pawns of a side that has more than one island
	EvidenceBitboards pawnIslandsEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return countPawnIslands(ctx.pos, c) > 1 ? ctx.pos.pieces[c][PAWN] : Bitboard{ 0 };
		});
	}

	//@return: pawn islands
	RawValues pawnIslandsRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ countPawnIslands(ctx.pos, c) };
		});
	}

	//@return: +30 per passed pawn, +15 more if there is another one on a neighbour file
	float passedPawnsScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			const Bitboard passed = ch::passedPawns(ctx.pos, c);
			const Bitboard connected = passed & BB::sideways(BB::fileFill(passed));
			return 30.0f * BB::popCount(passed) + 15.0f * BB::popCount(connected);
		});
	}

	//@return: the passed pawns
	EvidenceBitboards passedPawnsEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return ch::passedPawns(ctx.pos, c);
		});
	}

	//@return: passed pawns, how many of them have another one on a neighbour file
	RawValues passedPawnsRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			const Bitboard passed = ch::passedPawns(ctx.pos, c);
			const Bitboard connected = passed & BB::sideways(BB::fileFill(passed));
			return std::array{ int(BB::popCount(passed)), int(BB::popCount(connected)) };
		});
	}

	//@return: +100 if the c- and d-pawn stand side by side on the 4th rank or further
	float cAndDPawnsScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return cAndDPhalanx(ctx.pos, c) ? 100.0f : 0.0f;
		});
	}

	//@return: the c- and d-pawns standing side by side
	EvidenceBitboards cAndDPawnsEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return cAndDPhalanx(ctx.pos, c);
		});
	}

	//@return: c- and d-pawn side by side (0/1)
	RawValues cAndDPawnsRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(cAndDPhalanx(ctx.pos, c) != 0) };
		});
	}

	//@return: +20 per attack of an officer on an isolated or backwards enemy pawn
	float pressureOnWeaknessScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			float score = 0.0f;
			Bitboard weak = weakPawns(ctx.pos, !c);
			while (weak)
				score += 20.0f * BB::popCount(attackersToSquare(BB::popLSB(weak), c, ctx.pos) & ch::officers(ctx.pos, c));
			return score;
		});
	}

	//@return: the attacked weak pawns and the officers attacking them
	EvidenceBitboards pressureOnWeaknessEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			Bitboard result = 0;
			Bitboard weak = weakPawns(ctx.pos, !c);
			while (weak) {
				const Square sq = BB::popLSB(weak);
				const Bitboard attackers = attackersToSquare(sq, c, ctx.pos) & ch::officers(ctx.pos, c);
				if (attackers) result |= attackers | BB::oneSquareBB(sq);
			}
			return result;
		});
	}

	//@return: attacks on weak enemy pawns by knights, bishops, rooks, queens
	RawValues pressureOnWeaknessRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			std::array<int, 4> counts{};
			Bitboard weak = weakPawns(ctx.pos, !c);
			while (weak) {
				const auto attackers = ch::countOfficers(ctx.pos, c, attackersToSquare(BB::popLSB(weak), c, ctx.pos));
				for (std::size_t i = 0; i < counts.size(); ++i) counts[i] += attackers[i];
			}
			return counts;
		});
	}

	//@return: +20 per outpost: 4th-6th rank, defended by a pawn, never attackable by enemy pawns, no pawn on it
	float outpostSquaresScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return 20.0f * BB::popCount(ch::outpostSquares(ctx.pos, c));
		});
	}

	//@return: the outpost squares, occupied or not
	EvidenceBitboards outpostSquaresEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return ch::outpostSquares(ctx.pos, c);
		});
	}

	//@return: outposts on the 4th, 5th, 6th rank
	RawValues outpostSquaresRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			std::array<int, 3> counts{};
			Bitboard outposts = ch::outpostSquares(ctx.pos, c);
			while (outposts) ++counts[ch::relRank(c, BB::popLSB(outposts)) - 3];
			return counts;
		});
	}

	//Pawn dynamics
	//@return: +33 per push to an empty, defended square from which the pawn attacks an enemy pawn
	float pawnBreaksScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			float score = 0.0f;
			forEachPawnBreak(ctx.pos, c, [&](Square, Square) { score += 33.0f; });
			return score;
		});
	}

	//@return: the pawns that can break, their break squares and the enemy pawns hit from there, moves: those pushes (pseudo-legal)
	EvidenceBitboards pawnBreaksEvidence(const EvalContext& ctx) {
		EvidenceBitboards result = ch::evidence(ctx.pos, [&](Color c) {
			Bitboard result = 0;
			forEachPawnBreak(ctx.pos, c, [&](Square from, Square to) {
				result |= BB::oneSquareBB(from) | BB::oneSquareBB(to) | (getPawnAttacks(c, to) & ctx.pos.pieces[!c][PAWN]);
			});
			return result;
		});
		ch::addMoves(result, ctx.pos, [&](Color c, Square from, Square to) {
			bool is_break = false;
			forEachPawnBreak(ctx.pos, c, [&](Square break_from, Square break_to) {
				is_break |= from == break_from && to == break_to;
			});
			return is_break;
		});
		return result;
	}

	//@return: possible pawn breaks
	RawValues pawnBreaksRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			int count = 0;
			forEachPawnBreak(ctx.pos, c, [&](Square, Square) { ++count; });
			return std::array{ count };
		});
	}

	//@return: +50 per enemy pawn attacked by a pawn with more attackers than defenders (all pieces counted)
	float pawnLeversScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return 50.0f * BB::popCount(leveredPawns(ctx.pos, c));
		});
	}

	//@return: the underdefended pawns and the pawns attacking them, moves: those captures (pseudo-legal)
	EvidenceBitboards pawnLeversEvidence(const EvalContext& ctx) {
		EvidenceBitboards result = ch::evidence(ctx.pos, [&](Color c) {
			const Bitboard levered = leveredPawns(ctx.pos, c);
			return levered | (getAllPawnAttacks(!c, levered) & ctx.pos.pieces[c][PAWN]);
		});
		ch::addMoves(result, ctx.pos, [&](Color c, Square from, Square to) {
			return (ctx.pos.pieces[c][PAWN] & BB::oneSquareBB(from)) && (leveredPawns(ctx.pos, c) & BB::oneSquareBB(to));
		});
		return result;
	}

	//@return: underdefended enemy pawns attacked by a pawn
	RawValues pawnLeversRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(BB::popCount(leveredPawns(ctx.pos, c))) };
		});
	}

	//@return: +33 per unblocked pawn that is not passed yet, but has fewer enemy pawns guarding its way than own pawns helping (itself included)
	float passCandidatesScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return 33.0f * BB::popCount(passCandidates(ctx.pos, c));
		});
	}

	//@return: the candidates and the enemy pawns still guarding their way
	EvidenceBitboards passCandidatesEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			const Bitboard candidates = passCandidates(ctx.pos, c);
			Bitboard result = candidates;
			Bitboard left = candidates;
			while (left) result |= sentries(ctx.pos, c, BB::popLSB(left));
			return result;
		});
	}

	//@return: candidates
	RawValues passCandidatesRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(BB::popCount(passCandidates(ctx.pos, c))) };
		});
	}

	//@return: +5 / 10 / 20 / 45 / 80 per passed pawn on the 3rd / 4th / 5th / 6th / 7th rank
	float passedPawnAdvancementScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			constexpr float BONUS[8] = { 0.0f, 0.0f, 5.0f, 10.0f, 20.0f, 45.0f, 80.0f, 0.0f };
			float score = 0.0f;
			Bitboard passed = ch::passedPawns(ctx.pos, c);
			while (passed) score += BONUS[ch::relRank(c, BB::popLSB(passed))];
			return score;
		});
	}

	//@return: the passed pawns that left their 2nd rank
	EvidenceBitboards passedPawnAdvancementEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return ch::passedPawns(ctx.pos, c) & ~ch::relative(c, BB::rankBB(1));
		});
	}

	//@return: passed pawns on the 2nd, 3rd, 4th, 5th, 6th, 7th rank
	RawValues passedPawnAdvancementRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			std::array<int, 6> counts{};
			Bitboard passed = ch::passedPawns(ctx.pos, c);
			while (passed) ++counts[ch::relRank(c, BB::popLSB(passed)) - 1];
			return counts;
		});
	}

	//@return: -25 per piece of any color in front of an own passed pawn (an enemy directly in front belongs to blockadeSquares)
	float passedPawnPathScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			float score = 0.0f;
			Bitboard passed = ch::passedPawns(ctx.pos, c);
			while (passed) score -= 25.0f * BB::popCount(pathBlockers(ctx.pos, c, BB::popLSB(passed)));
			return score;
		});
	}

	//@return: the obstructed passed pawns and the pieces in their way
	EvidenceBitboards passedPawnPathEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			Bitboard result = 0;
			Bitboard passed = ch::passedPawns(ctx.pos, c);
			while (passed) {
				const Square pawn = BB::popLSB(passed);
				const Bitboard blockers = pathBlockers(ctx.pos, c, pawn);
				if (blockers) result |= blockers | BB::oneSquareBB(pawn);
			}
			return result;
		});
	}

	//@return: own pieces, enemy pieces in the way of own passed pawns
	RawValues passedPawnPathRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			std::array<int, 2> counts{};
			Bitboard passed = ch::passedPawns(ctx.pos, c);
			while (passed) {
				const Bitboard blockers = pathBlockers(ctx.pos, c, BB::popLSB(passed));
				counts[0] += BB::popCount(blockers & ctx.pos.color_occupancy[c]);
				counts[1] += BB::popCount(blockers & ctx.pos.color_occupancy[!c]);
			}
			return counts;
		});
	}

	//@return: +50 per rook looking at a passed pawn (own or enemy) from behind
	float rooksBehindPassedPawnsScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			float score = 0.0f;
			forEachRookBehindPassedPawn(ctx.pos, c, [&](Square, Square) { score += 50.0f; });
			return score;
		});
	}

	//@return: the rooks behind passed pawns and those pawns
	EvidenceBitboards rooksBehindPassedPawnsEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			Bitboard result = 0;
			forEachRookBehindPassedPawn(ctx.pos, c, [&](Square rook, Square pawn) {
				result |= BB::oneSquareBB(rook) | BB::oneSquareBB(pawn);
			});
			return result;
		});
	}

	//@return: rooks behind own passed pawns, behind enemy passed pawns
	RawValues rooksBehindPassedPawnsRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			std::array<int, 2> counts{};
			forEachRookBehindPassedPawn(ctx.pos, c, [&](Square, Square pawn) {
				++counts[(ctx.pos.pieces[c][PAWN] & BB::oneSquareBB(pawn)) ? 0 : 1];
			});
			return counts;
		});
	}

	//@return: +50 per passed pawn whose promotion square the enemy's only bishop can never control
	float passedPawnsOnBadBishopColorScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return 50.0f * BB::popCount(passedPawnsBishopCantStop(ctx.pos, c));
		});
	}

	//@return: those passed pawns and the bishop that can not stop them
	EvidenceBitboards passedPawnsOnBadBishopColorEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			const Bitboard pawns = passedPawnsBishopCantStop(ctx.pos, c);
			return pawns ? pawns | ctx.pos.pieces[!c][BISHOP] : Bitboard{ 0 };
		});
	}

	//@return: passed pawns the only enemy bishop can not stop
	RawValues passedPawnsOnBadBishopColorRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(BB::popCount(passedPawnsBishopCantStop(ctx.pos, c))) };
		});
	}
}
