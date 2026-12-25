#include "PrincipleFunctions.hpp"

#include "EngineTypes.hpp"
#include "PrincipleHelpers.hpp"

using enum ComponentId;


namespace principles {
	PrincipleResult outpostSquares(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ KNIGHTS_ON_OUTPOSTS, 1.0f },
			{ OUTPOST_SQUARES, 0.5f },
		});
	}

	PrincipleResult knightReroutes(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ KNIGHT_MOBILITY, 1.0f },
		});
	}

	PrincipleResult bishopQueenBatteries(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ BATTERIES, 1.0f },
		});
	}

	PrincipleResult createPins(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ PINS, 1.0f },
		});
	}

	PrincipleResult rooksOnOpenFiles(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ ROOK_ON_OPEN_FILE, 1.0f },
			{ ROOK_ON_SEVENTH, 0.5f },
		});
	}

	PrincipleResult rooksOnSemiOpenFiles(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ ROOK_ON_SEMI_OPEN_FILE, 1.0f },
			{ X_RAY_ATTACKS, 0.5f },
		});
	}
}
