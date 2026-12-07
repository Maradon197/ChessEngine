#include "PrincipleFunctions.hpp"

#include "DataTypes.hpp"
#include "EngineTypes.hpp"


namespace principles {
	float thisReturnsZeroPointFive(const EvalContext&) {
		return 0.6f;	//comedy
	}

	float developKnightsBeforeBishops(const EvalContext&) {
		return 0.0f;
	}

	float dontMoveSamePieceTwice(const EvalContext&) {
		return 0.0f;
	}

	float noEarlyQueenMoves(const EvalContext&) {
		return 0.0f;
	}

	float castleOftenEarly(const EvalContext&) {
		return 0.0f;
	}

	float centralizeRooks(const EvalContext&) {
		return 0.0f;
	}

	float unpinKnightsWithBishops(const EvalContext&) {
		return 0.0f;
	}

	float fianchettoSquares(const EvalContext&) {
		return 0.0f;
	}
}
