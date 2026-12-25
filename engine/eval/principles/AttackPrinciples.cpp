#include "PrincipleFunctions.hpp"

#include "EngineTypes.hpp"
#include "PrincipleHelpers.hpp"

using enum ComponentId;


namespace principles {
	PrincipleResult createThreats(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ THREATS_MVV_LVA, 1.0f },
			{ SAFE_CHECKS, 0.5f },
		});
	}

	PrincipleResult tempoWinningMoves(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ PAWN_HARASSMENT, 0.5f },
			{ THREATS_MVV_LVA, 0.5f },
			{ SAFE_CHECKS, 0.5f },
		});
	}

	PrincipleResult ruleOfPlusTwo(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ KING_ATTACKERS, 1.0f },
			{ KING_DEFENDERS, 1.0f },
		});
	}

	PrincipleResult keepAttackers(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ KING_HARASSERS, 1.0f },
			{ ATTACKER_DISTANCE, 0.5f },
		});
	}

	PrincipleResult coordinateAttackers(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ ATTACKER_COORDINATION, 1.0f },
			{ ATTACKER_DISTANCE, 0.25f },
		});
	}

	PrincipleResult lockDownCenter(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ CENTER_CONTROL, 0.5f },
			{ KING_ATTACKERS, 0.5f },
		});
	}

	PrincipleResult openUpCenter(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ PAWN_STORM_STRENGTH, 0.5f },
			{ PAWN_BREAKS, 0.5f },
			{ PAWN_LEVERS, 0.5f },
		});
	}

	PrincipleResult rookLifts(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ LIFTED_ROOK, 1.0f },
		});
	}

	PrincipleResult fAndHPawnStorms(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ PAWN_STORM_STRENGTH, 1.0f },
		});
	}
}
