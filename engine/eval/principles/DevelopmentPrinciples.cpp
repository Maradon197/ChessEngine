#include "PrincipleFunctions.hpp"

#include "EngineTypes.hpp"
#include "PrincipleHelpers.hpp"

using enum ComponentId;


namespace principles {
	PrincipleResult developKnightsBeforeBishops(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ KNIGHTS_DEVELOPED, 1.0f },
			{ BISHOPS_DEVELOPED, 0.5f },
		});
	}

	//TODO: needs the game history
	PrincipleResult dontMoveSamePieceTwice(const ComponentResults&) {
		return {};
	}

	PrincipleResult noEarlyQueenMoves(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ QUEEN_EXPOSURE, 1.0f },
		});
	}

	PrincipleResult castleOftenEarly(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ KING_CENTRALITY, -1.5f },
			{ PAWNS_IN_FRONT_OF_KING, 0.5f },
			{ KING_CAN_CASTLE, 0.15f },
		});
	}

	PrincipleResult centralizeRooks(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ CENTRAL_ROOKS, 1.0f },
			{ CONNECTED_ROOKS, 0.5f },
		});
	}

	//TODO: no component measures unpinning
	PrincipleResult unpinKnightsWithBishops(const ComponentResults&) {
		return {};
	}

	PrincipleResult fianchettoSquares(const ComponentResults& components) {
		return ph::weightedSum(components, {
			{ FIANCHETTOED_BISHOPS, 1.0f },
			{ LONG_DIAGONALS, 0.5f },
		});
	}
}
