#include "PrincipleFunctions.hpp"

#include "EngineTypes.hpp"
#include "PrincipleHelpers.hpp"

using enum ComponentId;


namespace principles {
	PrincipleResult contestTheCenter(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ CENTER_CONTROL, 1.0f },
		});
	}

	PrincipleResult kickOutPieces(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ PAWN_HARASSMENT, 1.0f },
		});
	}

	PrincipleResult takePawnSpace(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ BASE_CONTROL, 1.0f },
			{ KNIGHT_MOBILITY, 0.25f },
			{ BISHOP_MOBILITY, 0.25f },
		});
	}

	PrincipleResult cAndDPawnsTogether(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ C_AND_D_PAWNS, 1.0f },
		});
	}
}
