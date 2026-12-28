#include "ComponentFunctions.hpp"

#include <array>

#include "DataTypes.hpp"
#include "Bitboard.hpp"
#include "AttackTables.hpp"
#include "AttackDetector.hpp"
#include "EngineTypes.hpp"
#include "ComponentHelpers.hpp"


namespace {
	//blocking pawns on C and D files 
	//missing: what about pieces?
	//-> Idea: Blockades in center cound here as well, but this is not impl yet
	Bitboard lockedCenterPawns(const Position& pos, Color c) {
		const Bitboard blocked = pos.pieces[c][PAWN] & BB::forward(!c, pos.pieces[!c][PAWN]);
		const Bitboard d_pawn = blocked & BB::fileBB(3);
		const Bitboard e_pawn = blocked & BB::fileBB(4);
		return d_pawn && e_pawn ? d_pawn | e_pawn : Bitboard{ 0 };
	}

	//non-backrank non-attacked squares behind pawn chains 
	// (-> stands for chain sustainability)
	Bitboard safeBase(const Position& pos, Color c) {
		Bitboard result = 0;
		Bitboard behind = BB::rearSpan(c, ch::chainPawns(pos, c)) & ~ch::relative(c, BB::rankBB(0));
		while (behind) {
			const Square sq = BB::popLSB(behind);
			if (!isSquareAttacked(sq, !c, pos)) BB::addSquare(result, sq);
		}
		return result;
	}
}

namespace components {
	//@return: +10 per attack of a piece or pawn (no king) on d4, e4, d5 or e5
	float centerControlScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			float score = 0.0f;
			Bitboard center = ch::CENTER;
			while (center)
				score += 10.0f * BB::popCount(attackersToSquare(BB::popLSB(center), c, ctx.pos) & ~ctx.pos.pieces[c][KING]);
			return score;
		});
	}

	//@return: the pieces and pawns (no kings) that attack at least one center square
	EvidenceBitboards centerControlEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			Bitboard result = 0;
			Bitboard center = ch::CENTER;
			while (center) result |= attackersToSquare(BB::popLSB(center), c, ctx.pos);
			return result & ~ctx.pos.pieces[c][KING];
		});
	}

	//@return: attacks on d4, e4, d5, e5 by pawns, knights, bishops, rooks, queens
	RawValues centerControlRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			std::array<int, 5> counts{};
			Bitboard center = ch::CENTER;
			while (center) {
				const Bitboard attackers = attackersToSquare(BB::popLSB(center), c, ctx.pos);
				for (int type = PAWN; type <= QUEEN; ++type) counts[type] += BB::popCount(attackers & ctx.pos.pieces[c][type]);
			}
			return counts;
		});
	}

	//@return: 100 if the pawns on both the d- and the e-file block each other, else 0 (NOT signed: same value for both sides)
	float lockedCenterScore(const EvalContext& ctx) {
		return lockedCenterPawns(ctx.pos, WHITE) ? 100.0f : 0.0f;
	}

	//@return: the four d- and e-pawns that lock the center
	EvidenceBitboards lockedCenterEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return lockedCenterPawns(ctx.pos, c);
		});
	}

	//@return: center is locked (0/1, unsigned: own = enemy)
	RawValues lockedCenterRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(lockedCenterPawns(ctx.pos, c) != 0) };
		});
	}

	//@return: +5 per square behind an own pawn chain (2nd rank and up) that the enemy does not attack
	float baseControlScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return 5.0f * BB::popCount(safeBase(ctx.pos, c));
		});
	}

	//@return: the unattacked squares behind the pawn chains, including own pieces on them
	EvidenceBitboards baseControlEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return safeBase(ctx.pos, c);
		});
	}

	//@return: unattacked squares behind the own pawn chains
	RawValues baseControlRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(BB::popCount(safeBase(ctx.pos, c))) };
		});
	}
}
