#include "ComponentFunctions.hpp"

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
}
