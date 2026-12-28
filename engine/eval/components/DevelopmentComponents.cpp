#include "ComponentFunctions.hpp"

#include <array>

#include "DataTypes.hpp"
#include "Bitboard.hpp"
#include "AttackTables.hpp"
#include "AttackDetector.hpp"
#include "EngineTypes.hpp"
#include "ComponentHelpers.hpp"


namespace {
	Bitboard undevelopedKnights(const Position& pos, Color c) {
		return pos.pieces[c][KNIGHT] & ch::relative(c, BB::oneSquareBB(ch::B1) | BB::oneSquareBB(ch::G1));
	}

	Bitboard undevelopedBishops(const Position& pos, Color c) {
		return pos.pieces[c][BISHOP] & ch::relative(c, BB::oneSquareBB(ch::C1) | BB::oneSquareBB(ch::F1));
	}

	Bitboard centralRooks(const Position& pos, Color c) {
		return pos.pieces[c][ROOK] & ch::relative(c, BB::rankBB(0) | BB::rankBB(1)) & (BB::fileBB(3) | BB::fileBB(4));
	}

	//heuristic: exposed = not first two ranks
	Bitboard exposedQueens(const Position& pos, Color c) {
		return pos.pieces[c][QUEEN] & ~ch::relative(c, BB::rankBB(0) | BB::rankBB(1));
	}
}

namespace components {
	//@return: -50 per knight still on its home square, 0 once they moved
	float knightsDevelopedScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return -50.0f * BB::popCount(undevelopedKnights(ctx.pos, c));
		});
	}

	//@return: the knights still on their home squares
	EvidenceBitboards knightsDevelopedEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return undevelopedKnights(ctx.pos, c);
		});
	}

	//@return: knights still at home
	RawValues knightsDevelopedRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(BB::popCount(undevelopedKnights(ctx.pos, c))) };
		});
	}

	//@return: -50 per bishop still on its home square, 0 once they moved
	float bishopsDevelopedScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return -50.0f * BB::popCount(undevelopedBishops(ctx.pos, c));
		});
	}

	//@return: the bishops still on their home squares
	EvidenceBitboards bishopsDevelopedEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return undevelopedBishops(ctx.pos, c);
		});
	}

	//@return: bishops still at home
	RawValues bishopsDevelopedRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(BB::popCount(undevelopedBishops(ctx.pos, c))) };
		});
	}

	//@return: +50 per rook on the d/e-file on its own first two ranks
	float centralRooksScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return 50.0f * BB::popCount(centralRooks(ctx.pos, c));
		});
	}

	//@return: the rooks on the d/e-file on their own first two ranks
	EvidenceBitboards centralRooksEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return centralRooks(ctx.pos, c);
		});
	}

	//@return: rooks on the d/e-file on their first two ranks
	RawValues centralRooksRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(BB::popCount(centralRooks(ctx.pos, c))) };
		});
	}

	//@return: -25 per own knight / bishop still at home while the queen is beyond her 2nd rank, 0 if she is not
	float queenExposureScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			if (!exposedQueens(ctx.pos, c)) return 0.0f;
			return -25.0f * BB::popCount(undevelopedKnights(ctx.pos, c) | undevelopedBishops(ctx.pos, c));
		});
	}

	//@return: the queen that is out too early and the knights / bishops still at home
	EvidenceBitboards queenExposureEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			const Bitboard queens = exposedQueens(ctx.pos, c);
			const Bitboard at_home = undevelopedKnights(ctx.pos, c) | undevelopedBishops(ctx.pos, c);
			return queens && at_home ? queens | at_home : Bitboard{ 0 };
		});
	}

	//@return: queens beyond their 2nd rank, knights and bishops still at home in that case
	RawValues queenExposureRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			const Bitboard queens = exposedQueens(ctx.pos, c);
			const Bitboard at_home = undevelopedKnights(ctx.pos, c) | undevelopedBishops(ctx.pos, c);
			return std::array{ int(BB::popCount(queens)), queens ? int(BB::popCount(at_home)) : 0 };
		});
	}
}
