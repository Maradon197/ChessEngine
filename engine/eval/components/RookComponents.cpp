#include "ComponentFunctions.hpp"

#include "DataTypes.hpp"
#include "EngineTypes.hpp"


namespace components {
	float connectedRooksScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards connectedRooksEvidence(const EvalContext&) {
		return {};
	}

	float rookOnOpenFileScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards rookOnOpenFileEvidence(const EvalContext&) {
		return {};
	}

	float rookOnSemiOpenFileScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards rookOnSemiOpenFileEvidence(const EvalContext&) {
		return {};
	}

	float rookOnSeventhScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards rookOnSeventhEvidence(const EvalContext&) {
		return {};
	}

	float liftedRookScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards liftedRookEvidence(const EvalContext&) {
		return {};
	}

	float rookMobilityScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards rookMobilityEvidence(const EvalContext&) {
		return {};
	}
}
