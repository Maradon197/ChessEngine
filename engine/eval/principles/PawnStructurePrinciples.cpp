#include "PrincipleFunctions.hpp"

#include "EngineTypes.hpp"
#include "PrincipleHelpers.hpp"

using enum ComponentId;


namespace principles {
	PrincipleResult strongPawnChains(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ PAWN_CHAINS, 1.0f },
			{ BASE_CONTROL, 0.5f },
		});
	}

	PrincipleResult avoidUninfluentialDoubledPawns(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ DOUBLED_PAWNS, 1.0f },
		});
	}

	//TODO: no component measures the influence of doubled pawns
	PrincipleResult allowInfluentialDoubledPawns(const ComponentResults&) {
		return {};
	}

	PrincipleResult pawnBreaks(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ PAWN_BREAKS, 1.0f },
			{ PAWN_LEVERS, 0.5f },
		});
	}

	PrincipleResult attackBackwardsPawns(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ BACKWARDS_PAWNS, 1.0f },
			{ PRESSURE_ON_WEAKNESS, 0.5f },
		});
	}

	PrincipleResult blockIsolatedPawns(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ ISOLATED_PAWNS, 1.0f },
			{ PRESSURE_ON_WEAKNESS, 0.5f },
		});
	}

	PrincipleResult keepKingFilesClosed(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ OPEN_FILES_AT_KING, 1.0f },
			{ SEMI_OPEN_FILES_AT_KING, 0.5f },
			{ PAWNS_IN_FRONT_OF_KING, 0.5f },
		});
	}

	PrincipleResult createKingLuft(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ KING_LUFT, 1.0f },
		});
	}
}
