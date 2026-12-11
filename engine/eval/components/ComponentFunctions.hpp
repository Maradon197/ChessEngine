#ifndef INCLUDED__CHESS_ENGINE__COMPONENT_FUNCTIONS_HPP
#define INCLUDED__CHESS_ENGINE__COMPONENT_FUNCTIONS_HPP

#include "DataTypes.hpp"
#include "EngineTypes.hpp"


//Order matches ComponentId in EngineTypes.hpp
namespace components {
//KING

	//King safety
	float kingHarassersScore(const EvalContext& ctx);
	EvidenceBitboards kingHarassersEvidence(const EvalContext& ctx);
	float kingCentralityScore(const EvalContext& ctx);
	EvidenceBitboards kingCentralityEvidence(const EvalContext& ctx);
	float pawnsInFrontOfKingScore(const EvalContext& ctx);
	EvidenceBitboards pawnsInFrontOfKingEvidence(const EvalContext& ctx);
	float openFilesAtKingScore(const EvalContext& ctx);
	EvidenceBitboards openFilesAtKingEvidence(const EvalContext& ctx);
	float semiOpenFilesAtKingScore(const EvalContext& ctx);
	EvidenceBitboards semiOpenFilesAtKingEvidence(const EvalContext& ctx);
	float kingLuftScore(const EvalContext& ctx);
	EvidenceBitboards kingLuftEvidence(const EvalContext& ctx);
	float kingCanCastleScore(const EvalContext& ctx);
	EvidenceBitboards kingCanCastleEvidence(const EvalContext& ctx);

	//Attack pressure
	float kingAttackersScore(const EvalContext& ctx);
	EvidenceBitboards kingAttackersEvidence(const EvalContext& ctx);
	float kingDefendersScore(const EvalContext& ctx);
	EvidenceBitboards kingDefendersEvidence(const EvalContext& ctx);
	float attackerDistanceScore(const EvalContext& ctx);
	EvidenceBitboards attackerDistanceEvidence(const EvalContext& ctx);
	float attackerCoordinationScore(const EvalContext& ctx);
	EvidenceBitboards attackerCoordinationEvidence(const EvalContext& ctx);
	float pawnStormStrengthScore(const EvalContext& ctx);
	EvidenceBitboards pawnStormStrengthEvidence(const EvalContext& ctx);

	//King as a piece
	float kingPawnProximityScore(const EvalContext& ctx);
	EvidenceBitboards kingPawnProximityEvidence(const EvalContext& ctx);
	float kingKeySquaresOccupancyScore(const EvalContext& ctx);
	EvidenceBitboards kingKeySquaresOccupancyEvidence(const EvalContext& ctx);

//DEVELOPMENT

	float knightsDevelopedScore(const EvalContext& ctx);
	EvidenceBitboards knightsDevelopedEvidence(const EvalContext& ctx);
	float bishopsDevelopedScore(const EvalContext& ctx);
	EvidenceBitboards bishopsDevelopedEvidence(const EvalContext& ctx);
	float centralRooksScore(const EvalContext& ctx);
	EvidenceBitboards centralRooksEvidence(const EvalContext& ctx);
	float queenExposureScore(const EvalContext& ctx);
	EvidenceBitboards queenExposureEvidence(const EvalContext& ctx);

//INITIATIVE

	float threatsMvvLvaScore(const EvalContext& ctx);
	EvidenceBitboards threatsMvvLvaEvidence(const EvalContext& ctx);
	float pawnHarassmentScore(const EvalContext& ctx);
	EvidenceBitboards pawnHarassmentEvidence(const EvalContext& ctx);
	float safeChecksScore(const EvalContext& ctx);
	EvidenceBitboards safeChecksEvidence(const EvalContext& ctx);

//SPACE

	float centerControlScore(const EvalContext& ctx);
	EvidenceBitboards centerControlEvidence(const EvalContext& ctx);
	float lockedCenterScore(const EvalContext& ctx);
	EvidenceBitboards lockedCenterEvidence(const EvalContext& ctx);
	float baseControlScore(const EvalContext& ctx);
	EvidenceBitboards baseControlEvidence(const EvalContext& ctx);

//PAWNS

	//Pawn structure
	float pawnChainsScore(const EvalContext& ctx);
	EvidenceBitboards pawnChainsEvidence(const EvalContext& ctx);
	float doubledPawnsScore(const EvalContext& ctx);
	EvidenceBitboards doubledPawnsEvidence(const EvalContext& ctx);
	float isolatedPawnsScore(const EvalContext& ctx);
	EvidenceBitboards isolatedPawnsEvidence(const EvalContext& ctx);
	float backwardsPawnsScore(const EvalContext& ctx);
	EvidenceBitboards backwardsPawnsEvidence(const EvalContext& ctx);
	float pawnIslandsScore(const EvalContext& ctx);
	EvidenceBitboards pawnIslandsEvidence(const EvalContext& ctx);
	float passedPawnsScore(const EvalContext& ctx);
	EvidenceBitboards passedPawnsEvidence(const EvalContext& ctx);
	float cAndDPawnsScore(const EvalContext& ctx);
	EvidenceBitboards cAndDPawnsEvidence(const EvalContext& ctx);
	float pressureOnWeaknessScore(const EvalContext& ctx);
	EvidenceBitboards pressureOnWeaknessEvidence(const EvalContext& ctx);
	float outpostSquaresScore(const EvalContext& ctx);
	EvidenceBitboards outpostSquaresEvidence(const EvalContext& ctx);

	//Pawn dynamics
	float pawnBreaksScore(const EvalContext& ctx);
	EvidenceBitboards pawnBreaksEvidence(const EvalContext& ctx);
	float pawnLeversScore(const EvalContext& ctx);
	EvidenceBitboards pawnLeversEvidence(const EvalContext& ctx);
	float passCandidatesScore(const EvalContext& ctx);
	EvidenceBitboards passCandidatesEvidence(const EvalContext& ctx);
	float passedPawnAdvancementScore(const EvalContext& ctx);
	EvidenceBitboards passedPawnAdvancementEvidence(const EvalContext& ctx);
	float passedPawnPathScore(const EvalContext& ctx);
	EvidenceBitboards passedPawnPathEvidence(const EvalContext& ctx);
	float rooksBehindPassedPawnsScore(const EvalContext& ctx);
	EvidenceBitboards rooksBehindPassedPawnsEvidence(const EvalContext& ctx);
	float passedPawnsOnBadBishopColorScore(const EvalContext& ctx);
	EvidenceBitboards passedPawnsOnBadBishopColorEvidence(const EvalContext& ctx);

//KNIGHTS

	float knightsOnOutpostsScore(const EvalContext& ctx);
	EvidenceBitboards knightsOnOutpostsEvidence(const EvalContext& ctx);

	float knightMobilityScore(const EvalContext& ctx);
	EvidenceBitboards knightMobilityEvidence(const EvalContext& ctx);

//BISHOPS

	float fianchettoedBishopsScore(const EvalContext& ctx);
	EvidenceBitboards fianchettoedBishopsEvidence(const EvalContext& ctx);
	float goodBadBishopScore(const EvalContext& ctx);
	EvidenceBitboards goodBadBishopEvidence(const EvalContext& ctx);
	float bishopPairScore(const EvalContext& ctx);
	EvidenceBitboards bishopPairEvidence(const EvalContext& ctx);
	float oppositeColorBishopsScore(const EvalContext& ctx);
	EvidenceBitboards oppositeColorBishopsEvidence(const EvalContext& ctx);
	float bishopMobilityScore(const EvalContext& ctx);
	EvidenceBitboards bishopMobilityEvidence(const EvalContext& ctx);

//ROOKS

	float connectedRooksScore(const EvalContext& ctx);
	EvidenceBitboards connectedRooksEvidence(const EvalContext& ctx);
	float rookOnOpenFileScore(const EvalContext& ctx);
	EvidenceBitboards rookOnOpenFileEvidence(const EvalContext& ctx);
	float rookOnSemiOpenFileScore(const EvalContext& ctx);
	EvidenceBitboards rookOnSemiOpenFileEvidence(const EvalContext& ctx);
	float rookOnSeventhScore(const EvalContext& ctx);
	EvidenceBitboards rookOnSeventhEvidence(const EvalContext& ctx);
	float liftedRookScore(const EvalContext& ctx);
	EvidenceBitboards liftedRookEvidence(const EvalContext& ctx);
	float rookMobilityScore(const EvalContext& ctx);
	EvidenceBitboards rookMobilityEvidence(const EvalContext& ctx);

//GEOMETRY

	float blockadeSquaresScore(const EvalContext& ctx);
	EvidenceBitboards blockadeSquaresEvidence(const EvalContext& ctx);
	float pinsScore(const EvalContext& ctx);
	EvidenceBitboards pinsEvidence(const EvalContext& ctx);
	float xRayAttacksScore(const EvalContext& ctx);
	EvidenceBitboards xRayAttacksEvidence(const EvalContext& ctx);
	float longDiagonalsScore(const EvalContext& ctx);
	EvidenceBitboards longDiagonalsEvidence(const EvalContext& ctx);
	float batteriesScore(const EvalContext& ctx);
	EvidenceBitboards batteriesEvidence(const EvalContext& ctx);

//MISC

	float relativeLeadScore(const EvalContext& ctx);
	EvidenceBitboards relativeLeadEvidence(const EvalContext& ctx);
}

#endif //!INCLUDED__CHESS_ENGINE__COMPONENT_FUNCTIONS_HPP
