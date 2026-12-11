#include "ComponentFunctions.hpp"

#include "DataTypes.hpp"
#include "EngineTypes.hpp"


namespace components {
	float threatsMvvLvaScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards threatsMvvLvaEvidence(const EvalContext&) {
		return {};
	}

	float pawnHarassmentScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards pawnHarassmentEvidence(const EvalContext&) {
		return {};
	}

	float safeChecksScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards safeChecksEvidence(const EvalContext&) {
		return {};
	}
}
