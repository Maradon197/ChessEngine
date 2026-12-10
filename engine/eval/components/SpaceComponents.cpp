#include "ComponentFunctions.hpp"

#include "DataTypes.hpp"
#include "EngineTypes.hpp"


namespace components {
	float centerControlScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards centerControlEvidence(const EvalContext&) {
		return {};
	}

	float lockedCenterScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards lockedCenterEvidence(const EvalContext&) {
		return {};
	}

	float baseControlScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards baseControlEvidence(const EvalContext&) {
		return {};
	}
}
