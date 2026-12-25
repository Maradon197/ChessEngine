#ifndef INCLULDED__CHESS_ENGINE__COMPONENTS_HPP
#define INCLULDED__CHESS_ENGINE__COMPONENTS_HPP

#include <array>
#include <cstddef>
#include <vector>

#include "DataTypes.hpp"
#include "EngineTypes.hpp"

#include "ComponentFunctions.hpp"

ComponentResults evaluateAllScores(const EvalContext& ctx);
ComponentResults evaluateAllScoresWithEvidence(const EvalContext& ctx);
//all raw values in one row, in the order of ComponentId: own values, then enemy values (unsigned components only once)
std::vector<int> collectRawValues(const EvalContext& ctx);

inline constexpr std::array COMPONENTS = {
    //Order must match ComponentId in EngineTypes.hpp
    //KING

    //King safety
    ComponentInfo {
        .id = ComponentId::KING_HARASSERS,
        .calculateScore = components::kingHarassersScore,
        .gatherEvidence = components::kingHarassersEvidence,
        .gatherRawValues = components::kingHarassersRaw,
        .scope = ~Bitboard{0} //TODO: find a proper way to scope principles by function
    },
    ComponentInfo {
        .id = ComponentId::KING_CENTRALITY,
        .calculateScore = components::kingCentralityScore,
        .gatherEvidence = components::kingCentralityEvidence,
        .gatherRawValues = components::kingCentralityRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PAWNS_IN_FRONT_OF_KING,
        .calculateScore = components::pawnsInFrontOfKingScore,
        .gatherEvidence = components::pawnsInFrontOfKingEvidence,
        .gatherRawValues = components::pawnsInFrontOfKingRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::OPEN_FILES_AT_KING,
        .calculateScore = components::openFilesAtKingScore,
        .gatherEvidence = components::openFilesAtKingEvidence,
        .gatherRawValues = components::openFilesAtKingRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::SEMI_OPEN_FILES_AT_KING,
        .calculateScore = components::semiOpenFilesAtKingScore,
        .gatherEvidence = components::semiOpenFilesAtKingEvidence,
        .gatherRawValues = components::semiOpenFilesAtKingRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::KING_LUFT,
        .calculateScore = components::kingLuftScore,
        .gatherEvidence = components::kingLuftEvidence,
        .gatherRawValues = components::kingLuftRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::KING_CAN_CASTLE,
        .calculateScore = components::kingCanCastleScore,
        .gatherEvidence = components::kingCanCastleEvidence,
        .gatherRawValues = components::kingCanCastleRaw,
        .scope = ~Bitboard{0}
    },

    //Attack pressure
    ComponentInfo {
        .id = ComponentId::KING_ATTACKERS,
        .calculateScore = components::kingAttackersScore,
        .gatherEvidence = components::kingAttackersEvidence,
        .gatherRawValues = components::kingAttackersRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::KING_DEFENDERS,
        .calculateScore = components::kingDefendersScore,
        .gatherEvidence = components::kingDefendersEvidence,
        .gatherRawValues = components::kingDefendersRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::ATTACKER_DISTANCE,
        .calculateScore = components::attackerDistanceScore,
        .gatherEvidence = components::attackerDistanceEvidence,
        .gatherRawValues = components::attackerDistanceRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::ATTACKER_COORDINATION,
        .calculateScore = components::attackerCoordinationScore,
        .gatherEvidence = components::attackerCoordinationEvidence,
        .gatherRawValues = components::attackerCoordinationRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PAWN_STORM_STRENGTH,
        .calculateScore = components::pawnStormStrengthScore,
        .gatherEvidence = components::pawnStormStrengthEvidence,
        .gatherRawValues = components::pawnStormStrengthRaw,
        .scope = ~Bitboard{0}
    },

    //King as a piece
    ComponentInfo {
        .id = ComponentId::KING_PAWN_PROXIMITY,
        .calculateScore = components::kingPawnProximityScore,
        .gatherEvidence = components::kingPawnProximityEvidence,
        .gatherRawValues = components::kingPawnProximityRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::KING_KEY_SQUARES_OCCUPANCY,
        .calculateScore = components::kingKeySquaresOccupancyScore,
        .gatherEvidence = components::kingKeySquaresOccupancyEvidence,
        .gatherRawValues = components::kingKeySquaresOccupancyRaw,
        .scope = ~Bitboard{0}
    },

    //DEVELOPMENT

    ComponentInfo {
        .id = ComponentId::KNIGHTS_DEVELOPED,
        .calculateScore = components::knightsDevelopedScore,
        .gatherEvidence = components::knightsDevelopedEvidence,
        .gatherRawValues = components::knightsDevelopedRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::BISHOPS_DEVELOPED,
        .calculateScore = components::bishopsDevelopedScore,
        .gatherEvidence = components::bishopsDevelopedEvidence,
        .gatherRawValues = components::bishopsDevelopedRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::CENTRAL_ROOKS,
        .calculateScore = components::centralRooksScore,
        .gatherEvidence = components::centralRooksEvidence,
        .gatherRawValues = components::centralRooksRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::QUEEN_EXPOSURE,
        .calculateScore = components::queenExposureScore,
        .gatherEvidence = components::queenExposureEvidence,
        .gatherRawValues = components::queenExposureRaw,
        .scope = ~Bitboard{0}
    },

    //INITIATIVE

    ComponentInfo {
        .id = ComponentId::THREATS_MVV_LVA,
        .calculateScore = components::threatsMvvLvaScore,
        .gatherEvidence = components::threatsMvvLvaEvidence,
        .gatherRawValues = components::threatsMvvLvaRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PAWN_HARASSMENT,
        .calculateScore = components::pawnHarassmentScore,
        .gatherEvidence = components::pawnHarassmentEvidence,
        .gatherRawValues = components::pawnHarassmentRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::SAFE_CHECKS,
        .calculateScore = components::safeChecksScore,
        .gatherEvidence = components::safeChecksEvidence,
        .gatherRawValues = components::safeChecksRaw,
        .scope = ~Bitboard{0}
    },

    //SPACE

    ComponentInfo {
        .id = ComponentId::CENTER_CONTROL,
        .calculateScore = components::centerControlScore,
        .gatherEvidence = components::centerControlEvidence,
        .gatherRawValues = components::centerControlRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::LOCKED_CENTER,
        .calculateScore = components::lockedCenterScore,
        .gatherEvidence = components::lockedCenterEvidence,
        .gatherRawValues = components::lockedCenterRaw,
        .scope = ~Bitboard{0},
        .isSigned = false
    },
    ComponentInfo {
        .id = ComponentId::BASE_CONTROL,
        .calculateScore = components::baseControlScore,
        .gatherEvidence = components::baseControlEvidence,
        .gatherRawValues = components::baseControlRaw,
        .scope = ~Bitboard{0}
    },

    //PAWNS

    //Pawn structure
    ComponentInfo {
        .id = ComponentId::PAWN_CHAINS,
        .calculateScore = components::pawnChainsScore,
        .gatherEvidence = components::pawnChainsEvidence,
        .gatherRawValues = components::pawnChainsRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::DOUBLED_PAWNS,
        .calculateScore = components::doubledPawnsScore,
        .gatherEvidence = components::doubledPawnsEvidence,
        .gatherRawValues = components::doubledPawnsRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::ISOLATED_PAWNS,
        .calculateScore = components::isolatedPawnsScore,
        .gatherEvidence = components::isolatedPawnsEvidence,
        .gatherRawValues = components::isolatedPawnsRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::BACKWARDS_PAWNS,
        .calculateScore = components::backwardsPawnsScore,
        .gatherEvidence = components::backwardsPawnsEvidence,
        .gatherRawValues = components::backwardsPawnsRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PAWN_ISLANDS,
        .calculateScore = components::pawnIslandsScore,
        .gatherEvidence = components::pawnIslandsEvidence,
        .gatherRawValues = components::pawnIslandsRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PASSED_PAWNS,
        .calculateScore = components::passedPawnsScore,
        .gatherEvidence = components::passedPawnsEvidence,
        .gatherRawValues = components::passedPawnsRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::C_AND_D_PAWNS,
        .calculateScore = components::cAndDPawnsScore,
        .gatherEvidence = components::cAndDPawnsEvidence,
        .gatherRawValues = components::cAndDPawnsRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PRESSURE_ON_WEAKNESS,
        .calculateScore = components::pressureOnWeaknessScore,
        .gatherEvidence = components::pressureOnWeaknessEvidence,
        .gatherRawValues = components::pressureOnWeaknessRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::OUTPOST_SQUARES,
        .calculateScore = components::outpostSquaresScore,
        .gatherEvidence = components::outpostSquaresEvidence,
        .gatherRawValues = components::outpostSquaresRaw,
        .scope = ~Bitboard{0}
    },

    //Pawn dynamics
    ComponentInfo {
        .id = ComponentId::PAWN_BREAKS,
        .calculateScore = components::pawnBreaksScore,
        .gatherEvidence = components::pawnBreaksEvidence,
        .gatherRawValues = components::pawnBreaksRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PAWN_LEVERS,
        .calculateScore = components::pawnLeversScore,
        .gatherEvidence = components::pawnLeversEvidence,
        .gatherRawValues = components::pawnLeversRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PASS_CANDIDATES,
        .calculateScore = components::passCandidatesScore,
        .gatherEvidence = components::passCandidatesEvidence,
        .gatherRawValues = components::passCandidatesRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PASSED_PAWN_ADVANCEMENT,
        .calculateScore = components::passedPawnAdvancementScore,
        .gatherEvidence = components::passedPawnAdvancementEvidence,
        .gatherRawValues = components::passedPawnAdvancementRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PASSED_PAWN_PATH,
        .calculateScore = components::passedPawnPathScore,
        .gatherEvidence = components::passedPawnPathEvidence,
        .gatherRawValues = components::passedPawnPathRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::ROOKS_BEHIND_PASSED_PAWNS,
        .calculateScore = components::rooksBehindPassedPawnsScore,
        .gatherEvidence = components::rooksBehindPassedPawnsEvidence,
        .gatherRawValues = components::rooksBehindPassedPawnsRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PASSED_PAWNS_ON_BAD_BISHOP_COLOR,
        .calculateScore = components::passedPawnsOnBadBishopColorScore,
        .gatherEvidence = components::passedPawnsOnBadBishopColorEvidence,
        .gatherRawValues = components::passedPawnsOnBadBishopColorRaw,
        .scope = ~Bitboard{0}
    },

    //KNIGHTS

    ComponentInfo {
        .id = ComponentId::KNIGHTS_ON_OUTPOSTS,
        .calculateScore = components::knightsOnOutpostsScore,
        .gatherEvidence = components::knightsOnOutpostsEvidence,
        .gatherRawValues = components::knightsOnOutpostsRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::KNIGHT_MOBILITY,
        .calculateScore = components::knightMobilityScore,
        .gatherEvidence = components::knightMobilityEvidence,
        .gatherRawValues = components::knightMobilityRaw,
        .scope = ~Bitboard{0}
    },

    //BISHOPS

    ComponentInfo {
        .id = ComponentId::FIANCHETTOED_BISHOPS,
        .calculateScore = components::fianchettoedBishopsScore,
        .gatherEvidence = components::fianchettoedBishopsEvidence,
        .gatherRawValues = components::fianchettoedBishopsRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::GOOD_BAD_BISHOP,
        .calculateScore = components::goodBadBishopScore,
        .gatherEvidence = components::goodBadBishopEvidence,
        .gatherRawValues = components::goodBadBishopRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::BISHOP_PAIR,
        .calculateScore = components::bishopPairScore,
        .gatherEvidence = components::bishopPairEvidence,
        .gatherRawValues = components::bishopPairRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::OPPOSITE_COLOR_BISHOPS,
        .calculateScore = components::oppositeColorBishopsScore,
        .gatherEvidence = components::oppositeColorBishopsEvidence,
        .gatherRawValues = components::oppositeColorBishopsRaw,
        .scope = ~Bitboard{0},
        .isSigned = false
    },
    ComponentInfo {
        .id = ComponentId::BISHOP_MOBILITY,
        .calculateScore = components::bishopMobilityScore,
        .gatherEvidence = components::bishopMobilityEvidence,
        .gatherRawValues = components::bishopMobilityRaw,
        .scope = ~Bitboard{0}
    },

    //ROOKS

    ComponentInfo {
        .id = ComponentId::CONNECTED_ROOKS,
        .calculateScore = components::connectedRooksScore,
        .gatherEvidence = components::connectedRooksEvidence,
        .gatherRawValues = components::connectedRooksRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::ROOK_ON_OPEN_FILE,
        .calculateScore = components::rookOnOpenFileScore,
        .gatherEvidence = components::rookOnOpenFileEvidence,
        .gatherRawValues = components::rookOnOpenFileRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::ROOK_ON_SEMI_OPEN_FILE,
        .calculateScore = components::rookOnSemiOpenFileScore,
        .gatherEvidence = components::rookOnSemiOpenFileEvidence,
        .gatherRawValues = components::rookOnSemiOpenFileRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::ROOK_ON_SEVENTH,
        .calculateScore = components::rookOnSeventhScore,
        .gatherEvidence = components::rookOnSeventhEvidence,
        .gatherRawValues = components::rookOnSeventhRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::LIFTED_ROOK,
        .calculateScore = components::liftedRookScore,
        .gatherEvidence = components::liftedRookEvidence,
        .gatherRawValues = components::liftedRookRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::ROOK_MOBILITY,
        .calculateScore = components::rookMobilityScore,
        .gatherEvidence = components::rookMobilityEvidence,
        .gatherRawValues = components::rookMobilityRaw,
        .scope = ~Bitboard{0}
    },

    //GEOMETRY

    ComponentInfo {
        .id = ComponentId::BLOCKADE_SQUARES,
        .calculateScore = components::blockadeSquaresScore,
        .gatherEvidence = components::blockadeSquaresEvidence,
        .gatherRawValues = components::blockadeSquaresRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PINS,
        .calculateScore = components::pinsScore,
        .gatherEvidence = components::pinsEvidence,
        .gatherRawValues = components::pinsRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::X_RAY_ATTACKS,
        .calculateScore = components::xRayAttacksScore,
        .gatherEvidence = components::xRayAttacksEvidence,
        .gatherRawValues = components::xRayAttacksRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::LONG_DIAGONALS,
        .calculateScore = components::longDiagonalsScore,
        .gatherEvidence = components::longDiagonalsEvidence,
        .gatherRawValues = components::longDiagonalsRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::BATTERIES,
        .calculateScore = components::batteriesScore,
        .gatherEvidence = components::batteriesEvidence,
        .gatherRawValues = components::batteriesRaw,
        .scope = ~Bitboard{0}
    },

    //MISC

    ComponentInfo {
        .id = ComponentId::RELATIVE_LEAD,
        .calculateScore = components::relativeLeadScore,
        .gatherEvidence = components::relativeLeadEvidence,
        .gatherRawValues = components::relativeLeadRaw,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::QUEEN_ON_BOARD,
        .calculateScore = components::queenOnBoardScore,
        .gatherEvidence = components::queenOnBoardEvidence,
        .gatherRawValues = components::queenOnBoardRaw,
        .scope = ~Bitboard{0}
    }
};

namespace detail {
    constexpr bool componentOrderMatchesIds() {
        for (std::size_t i = 0; i < COMPONENTS.size(); ++i) {
            if (COMPONENTS[i].id != static_cast<ComponentId>(i)) return false;
        }
        return true;
    }
}

static_assert(COMPONENTS.size() == static_cast<std::size_t>(ComponentId::COUNT),
    "COMPONENTS must have exactly one entry per ComponentId");
static_assert(detail::componentOrderMatchesIds(),
    "COMPONENTS order must match ComponentId order in EngineTypes.hpp");

#endif //!INCLULDED__CHESS_ENGINE__COMPONENTS_HPP
