#include "ComponentFunctions.hpp"

#include <array>

#include "DataTypes.hpp"
#include "Bitboard.hpp"
#include "AttackTables.hpp"
#include "AttackDetector.hpp"
#include "EngineTypes.hpp"
#include "ComponentHelpers.hpp"


namespace {
	int material(const Position& pos, Color c) {
		int sum = 0;
		for (int type = PAWN; type <= QUEEN; ++type)
			sum += Evaluator::MATERIAL[type] * BB::popCount(pos.pieces[c][type]);
		return sum;
	}
}

namespace components {
	//@return: 400 * material lead / material of both sides, so a pawn up is ~5 with all pieces and 100 with one pawn left
	float relativeLeadScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			const int total = material(ctx.pos, WHITE) + material(ctx.pos, BLACK);
			return total ? 400.0f * material(ctx.pos, c) / total : 0.0f;
		});
	}

	//@return: all pieces and pawns (no king) of the side that is ahead
	EvidenceBitboards relativeLeadEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return material(ctx.pos, c) > material(ctx.pos, !c) ? ctx.pos.color_occupancy[c] & ~ctx.pos.pieces[c][KING] : Bitboard{ 0 };
		});
	}

	//@return: material lead in 1/1000 of all material on the board, 0 if not ahead
	RawValues relativeLeadRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			const int own = material(ctx.pos, c), enemy = material(ctx.pos, !c);
			return std::array{ own > enemy ? 1000 * (own - enemy) / (own + enemy) : 0 };
		});
	}

	//@return: +100 for having a queen, so 0 if both sides or no side has one
	float queenOnBoardScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return ctx.pos.pieces[c][QUEEN] ? 100.0f : 0.0f;
		});
	}

	//@return: all queens
	EvidenceBitboards queenOnBoardEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return ctx.pos.pieces[c][QUEEN];
		});
	}

	//@return: has a queen (0/1)
	RawValues queenOnBoardRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(ctx.pos.pieces[c][QUEEN] != 0) };
		});
	}
}
