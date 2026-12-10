#include "ComponentFunctions.hpp"

#include "DataTypes.hpp"
#include "EngineTypes.hpp"


namespace components {
	float knightsDevelopedScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards knightsDevelopedEvidence(const EvalContext&) {
		return {};
	}

	float bishopsDevelopedScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards bishopsDevelopedEvidence(const EvalContext&) {
		return {};
	}

	float centralRooksScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards centralRooksEvidence(const EvalContext&) {
		return {};
	}

	float queenExposureScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards queenExposureEvidence(const EvalContext&) {
		return {};
	}
}
