#include "ComponentFunctions.hpp"

#include "DataTypes.hpp"
#include "EngineTypes.hpp"


namespace components {
	float blockadeSquaresScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards blockadeSquaresEvidence(const EvalContext&) {
		return {};
	}

	float pinsScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards pinsEvidence(const EvalContext&) {
		return {};
	}

	float xRayAttacksScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards xRayAttacksEvidence(const EvalContext&) {
		return {};
	}

	float longDiagonalsScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards longDiagonalsEvidence(const EvalContext&) {
		return {};
	}

	float batteriesScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards batteriesEvidence(const EvalContext&) {
		return {};
	}
}
