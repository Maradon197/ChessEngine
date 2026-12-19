#include "ComponentFunctions.hpp"

#include "DataTypes.hpp"
#include "EngineTypes.hpp"


namespace components {
	//King safety
	float kingHarassersScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards kingHarassersEvidence(const EvalContext&) {
		return {};
	}

	float kingCentralityScore(const EvalContext&) {
		int centrality = 1;
		return 0.0f;
	}

	EvidenceBitboards kingCentralityEvidence(const EvalContext&) {
		return {};
	}

	float pawnsInFrontOfKingScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards pawnsInFrontOfKingEvidence(const EvalContext&) {
		return {};
	}

	float openFilesAtKingScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards openFilesAtKingEvidence(const EvalContext&) {
		return {};
	}

	float semiOpenFilesAtKingScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards semiOpenFilesAtKingEvidence(const EvalContext&) {
		return {};
	}

	float kingLuftScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards kingLuftEvidence(const EvalContext&) {
		return {};
	}

	float kingCanCastleScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards kingCanCastleEvidence(const EvalContext&) {
		return {};
	}

	//Attack pressure
	float kingAttackersScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards kingAttackersEvidence(const EvalContext&) {
		return {};
	}

	float kingDefendersScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards kingDefendersEvidence(const EvalContext&) {
		return {};
	}

	float attackerDistanceScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards attackerDistanceEvidence(const EvalContext&) {
		return {};
	}

	float attackerCoordinationScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards attackerCoordinationEvidence(const EvalContext&) {
		return {};
	}

	float pawnStormStrengthScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards pawnStormStrengthEvidence(const EvalContext&) {
		return {};
	}

	//King as a piece
	float kingPawnProximityScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards kingPawnProximityEvidence(const EvalContext&) {
		return {};
	}

	float kingKeySquaresOccupancyScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards kingKeySquaresOccupancyEvidence(const EvalContext&) {
		return {};
	}
}
