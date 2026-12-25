#include "PrincipleFunctions.hpp"

#include "EngineTypes.hpp"
#include "PrincipleHelpers.hpp"

using enum ComponentId;


namespace principles {
	PrincipleResult tradeWhenUpMaterial(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ RELATIVE_LEAD, 1.0f },
		});
	}

	//TODO: needs an "only without queens" condition
	PrincipleResult activateKingWithoutQueens(const ComponentResults&) {
		return {};
	}

	//TODO: no component measures the back rank
	PrincipleResult kingOffBackRank(const ComponentResults&) {
		return {};
	}

	PrincipleResult createPassedPawns(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ PASSED_PAWNS, 1.0f },
			{ PASS_CANDIDATES, 0.5f },
		});
	}

	PrincipleResult pushPassedPawns(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ PASSED_PAWN_ADVANCEMENT, 1.0f },
			{ PASSED_PAWN_PATH, 0.5f },
		});
	}

	PrincipleResult rooksBehindPassedPawns(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ ROOKS_BEHIND_PASSED_PAWNS, 1.0f },
		});
	}

	PrincipleResult blockadeSquares(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ BLOCKADE_SQUARES, 1.0f },
		});
	}

	//TODO: no component knows which pieces attack the blockader
	PrincipleResult bishopBlockadeSquares(const ComponentResults&) {
		return {};
	}

	PrincipleResult pushBadBishopPawns(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ PASSED_PAWNS_ON_BAD_BISHOP_COLOR, 1.0f },
		});
	}
}
