#include "ComponentFunctions.hpp"

#include "DataTypes.hpp"
#include "EngineTypes.hpp"


namespace components {
	float fianchettoedBishopsScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards fianchettoedBishopsEvidence(const EvalContext&) {
		return {};
	}

	float goodBadBishopScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards goodBadBishopEvidence(const EvalContext&) {
		return {};
	}

	float bishopPairScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards bishopPairEvidence(const EvalContext&) {
		return {};
	}

	float oppositeColorBishopsScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards oppositeColorBishopsEvidence(const EvalContext&) {
		return {};
	}

	float bishopMobilityScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards bishopMobilityEvidence(const EvalContext&) {
		return {};
	}
}
