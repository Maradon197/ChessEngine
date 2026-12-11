#include "ComponentFunctions.hpp"

#include "DataTypes.hpp"
#include "EngineTypes.hpp"


namespace components {
	//Pawn structure
	float pawnChainsScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards pawnChainsEvidence(const EvalContext&) {
		return {};
	}

	float doubledPawnsScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards doubledPawnsEvidence(const EvalContext&) {
		return {};
	}

	float isolatedPawnsScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards isolatedPawnsEvidence(const EvalContext&) {
		return {};
	}

	float backwardsPawnsScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards backwardsPawnsEvidence(const EvalContext&) {
		return {};
	}

	float pawnIslandsScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards pawnIslandsEvidence(const EvalContext&) {
		return {};
	}

	float passedPawnsScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards passedPawnsEvidence(const EvalContext&) {
		return {};
	}

	float cAndDPawnsScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards cAndDPawnsEvidence(const EvalContext&) {
		return {};
	}

	float pressureOnWeaknessScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards pressureOnWeaknessEvidence(const EvalContext&) {
		return {};
	}

	float outpostSquaresScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards outpostSquaresEvidence(const EvalContext&) {
		return {};
	}

	//Pawn dynamics
	float pawnBreaksScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards pawnBreaksEvidence(const EvalContext&) {
		return {};
	}

	float pawnLeversScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards pawnLeversEvidence(const EvalContext&) {
		return {};
	}

	float passCandidatesScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards passCandidatesEvidence(const EvalContext&) {
		return {};
	}

	float passedPawnAdvancementScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards passedPawnAdvancementEvidence(const EvalContext&) {
		return {};
	}

	float passedPawnPathScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards passedPawnPathEvidence(const EvalContext&) {
		return {};
	}

	float rooksBehindPassedPawnsScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards rooksBehindPassedPawnsEvidence(const EvalContext&) {
		return {};
	}

	float passedPawnsOnBadBishopColorScore(const EvalContext&) {
		return 0.0f;
	}

	EvidenceBitboards passedPawnsOnBadBishopColorEvidence(const EvalContext&) {
		return {};
	}
}
