#include "ComponentFunctions.hpp"

#include "DataTypes.hpp"
#include "EngineTypes.hpp"


namespace components {
	float knightsOnOutpostsScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards knightsOnOutpostsEvidence(const EvalContext&) {
		return {};
	}

	float knightMobilityScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards knightMobilityEvidence(const EvalContext&) {
		return {};
	}
}
