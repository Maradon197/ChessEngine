#include "ComponentFunctions.hpp"

#include "DataTypes.hpp"
#include "EngineTypes.hpp"


namespace components {
	float relativeLeadScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards relativeLeadEvidence(const EvalContext&) {
		return {};
	}
}
