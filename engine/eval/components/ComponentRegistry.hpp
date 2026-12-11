#ifndef INCLULDED__CHESS_ENGINE__COMPONENTS_HPP
#define INCLULDED__CHESS_ENGINE__COMPONENTS_HPP

#include <array>
#include <cstddef>

#include "DataTypes.hpp"
#include "EngineTypes.hpp"

#include "ComponentFunctions.hpp"

std::array<ComponentResult, size_t(ComponentId::COUNT)> evaluateAllScores(const EvalContext& ctx);
std::array<ComponentResult, size_t(ComponentId::COUNT)> evaluateAllScoresWithEvidence(const EvalContext& ctx);

inline constexpr std::array COMPONENTS = {
    //Order must match ComponentId in EngineTypes.hpp
    //KING

    //King safety
    ComponentInfo {
        .id = ComponentId::KING_HARASSERS,
        .calculateScore = components::kingHarassersScore,
        .gatherEvidence = components::kingHarassersEvidence,
        .scope = ~Bitboard{0} //TODO: find a proper way to scope principles by function
    },
    ComponentInfo {
        .id = ComponentId::KING_CENTRALITY,
        .calculateScore = components::kingCentralityScore,
        .gatherEvidence = components::kingCentralityEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PAWNS_IN_FRONT_OF_KING,
        .calculateScore = components::pawnsInFrontOfKingScore,
        .gatherEvidence = components::pawnsInFrontOfKingEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::OPEN_FILES_AT_KING,
        .calculateScore = components::openFilesAtKingScore,
        .gatherEvidence = components::openFilesAtKingEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::SEMI_OPEN_FILES_AT_KING,
        .calculateScore = components::semiOpenFilesAtKingScore,
        .gatherEvidence = components::semiOpenFilesAtKingEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::KING_LUFT,
        .calculateScore = components::kingLuftScore,
        .gatherEvidence = components::kingLuftEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::KING_CAN_CASTLE,
        .calculateScore = components::kingCanCastleScore,
        .gatherEvidence = components::kingCanCastleEvidence,
        .scope = ~Bitboard{0}
    },

    //Attack pressure
    ComponentInfo {
        .id = ComponentId::KING_ATTACKERS,
        .calculateScore = components::kingAttackersScore,
        .gatherEvidence = components::kingAttackersEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::KING_DEFENDERS,
        .calculateScore = components::kingDefendersScore,
        .gatherEvidence = components::kingDefendersEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::ATTACKER_DISTANCE,
        .calculateScore = components::attackerDistanceScore,
        .gatherEvidence = components::attackerDistanceEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::ATTACKER_COORDINATION,
        .calculateScore = components::attackerCoordinationScore,
        .gatherEvidence = components::attackerCoordinationEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PAWN_STORM_STRENGTH,
        .calculateScore = components::pawnStormStrengthScore,
        .gatherEvidence = components::pawnStormStrengthEvidence,
        .scope = ~Bitboard{0}
    },

    //King as a piece
    ComponentInfo {
        .id = ComponentId::KING_PAWN_PROXIMITY,
        .calculateScore = components::kingPawnProximityScore,
        .gatherEvidence = components::kingPawnProximityEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::KING_KEY_SQUARES_OCCUPANCY,
        .calculateScore = components::kingKeySquaresOccupancyScore,
        .gatherEvidence = components::kingKeySquaresOccupancyEvidence,
        .scope = ~Bitboard{0}
    },

    //DEVELOPMENT

    ComponentInfo {
        .id = ComponentId::KNIGHTS_DEVELOPED,
        .calculateScore = components::knightsDevelopedScore,
        .gatherEvidence = components::knightsDevelopedEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::BISHOPS_DEVELOPED,
        .calculateScore = components::bishopsDevelopedScore,
        .gatherEvidence = components::bishopsDevelopedEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::CENTRAL_ROOKS,
        .calculateScore = components::centralRooksScore,
        .gatherEvidence = components::centralRooksEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::QUEEN_EXPOSURE,
        .calculateScore = components::queenExposureScore,
        .gatherEvidence = components::queenExposureEvidence,
        .scope = ~Bitboard{0}
    },

    //INITIATIVE

    ComponentInfo {
        .id = ComponentId::THREATS_MVV_LVA,
        .calculateScore = components::threatsMvvLvaScore,
        .gatherEvidence = components::threatsMvvLvaEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PAWN_HARASSMENT,
        .calculateScore = components::pawnHarassmentScore,
        .gatherEvidence = components::pawnHarassmentEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::SAFE_CHECKS,
        .calculateScore = components::safeChecksScore,
        .gatherEvidence = components::safeChecksEvidence,
        .scope = ~Bitboard{0}
    },

    //SPACE

    ComponentInfo {
        .id = ComponentId::CENTER_CONTROL,
        .calculateScore = components::centerControlScore,
        .gatherEvidence = components::centerControlEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::LOCKED_CENTER,
        .calculateScore = components::lockedCenterScore,
        .gatherEvidence = components::lockedCenterEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::BASE_CONTROL,
        .calculateScore = components::baseControlScore,
        .gatherEvidence = components::baseControlEvidence,
        .scope = ~Bitboard{0}
    },

    //PAWNS

    //Pawn structure
    ComponentInfo {
        .id = ComponentId::PAWN_CHAINS,
        .calculateScore = components::pawnChainsScore,
        .gatherEvidence = components::pawnChainsEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::DOUBLED_PAWNS,
        .calculateScore = components::doubledPawnsScore,
        .gatherEvidence = components::doubledPawnsEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::ISOLATED_PAWNS,
        .calculateScore = components::isolatedPawnsScore,
        .gatherEvidence = components::isolatedPawnsEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::BACKWARDS_PAWNS,
        .calculateScore = components::backwardsPawnsScore,
        .gatherEvidence = components::backwardsPawnsEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PAWN_ISLANDS,
        .calculateScore = components::pawnIslandsScore,
        .gatherEvidence = components::pawnIslandsEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PASSED_PAWNS,
        .calculateScore = components::passedPawnsScore,
        .gatherEvidence = components::passedPawnsEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::C_AND_D_PAWNS,
        .calculateScore = components::cAndDPawnsScore,
        .gatherEvidence = components::cAndDPawnsEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PRESSURE_ON_WEAKNESS,
        .calculateScore = components::pressureOnWeaknessScore,
        .gatherEvidence = components::pressureOnWeaknessEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::OUTPOST_SQUARES,
        .calculateScore = components::outpostSquaresScore,
        .gatherEvidence = components::outpostSquaresEvidence,
        .scope = ~Bitboard{0}
    },

    //Pawn dynamics
    ComponentInfo {
        .id = ComponentId::PAWN_BREAKS,
        .calculateScore = components::pawnBreaksScore,
        .gatherEvidence = components::pawnBreaksEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PAWN_LEVERS,
        .calculateScore = components::pawnLeversScore,
        .gatherEvidence = components::pawnLeversEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PASS_CANDIDATES,
        .calculateScore = components::passCandidatesScore,
        .gatherEvidence = components::passCandidatesEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PASSED_PAWN_ADVANCEMENT,
        .calculateScore = components::passedPawnAdvancementScore,
        .gatherEvidence = components::passedPawnAdvancementEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PASSED_PAWN_PATH,
        .calculateScore = components::passedPawnPathScore,
        .gatherEvidence = components::passedPawnPathEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::ROOKS_BEHIND_PASSED_PAWNS,
        .calculateScore = components::rooksBehindPassedPawnsScore,
        .gatherEvidence = components::rooksBehindPassedPawnsEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PASSED_PAWNS_ON_BAD_BISHOP_COLOR,
        .calculateScore = components::passedPawnsOnBadBishopColorScore,
        .gatherEvidence = components::passedPawnsOnBadBishopColorEvidence,
        .scope = ~Bitboard{0}
    },

    //KNIGHTS

    ComponentInfo {
        .id = ComponentId::KNIGHTS_ON_OUTPOSTS,
        .calculateScore = components::knightsOnOutpostsScore,
        .gatherEvidence = components::knightsOnOutpostsEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::KNIGHT_MOBILITY,
        .calculateScore = components::knightMobilityScore,
        .gatherEvidence = components::knightMobilityEvidence,
        .scope = ~Bitboard{0}
    },

    //BISHOPS

    ComponentInfo {
        .id = ComponentId::FIANCHETTOED_BISHOPS,
        .calculateScore = components::fianchettoedBishopsScore,
        .gatherEvidence = components::fianchettoedBishopsEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::GOOD_BAD_BISHOP,
        .calculateScore = components::goodBadBishopScore,
        .gatherEvidence = components::goodBadBishopEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::BISHOP_PAIR,
        .calculateScore = components::bishopPairScore,
        .gatherEvidence = components::bishopPairEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::OPPOSITE_COLOR_BISHOPS,
        .calculateScore = components::oppositeColorBishopsScore,
        .gatherEvidence = components::oppositeColorBishopsEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::BISHOP_MOBILITY,
        .calculateScore = components::bishopMobilityScore,
        .gatherEvidence = components::bishopMobilityEvidence,
        .scope = ~Bitboard{0}
    },

    //ROOKS

    ComponentInfo {
        .id = ComponentId::CONNECTED_ROOKS,
        .calculateScore = components::connectedRooksScore,
        .gatherEvidence = components::connectedRooksEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::ROOK_ON_OPEN_FILE,
        .calculateScore = components::rookOnOpenFileScore,
        .gatherEvidence = components::rookOnOpenFileEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::ROOK_ON_SEMI_OPEN_FILE,
        .calculateScore = components::rookOnSemiOpenFileScore,
        .gatherEvidence = components::rookOnSemiOpenFileEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::ROOK_ON_SEVENTH,
        .calculateScore = components::rookOnSeventhScore,
        .gatherEvidence = components::rookOnSeventhEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::LIFTED_ROOK,
        .calculateScore = components::liftedRookScore,
        .gatherEvidence = components::liftedRookEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::ROOK_MOBILITY,
        .calculateScore = components::rookMobilityScore,
        .gatherEvidence = components::rookMobilityEvidence,
        .scope = ~Bitboard{0}
    },

    //GEOMETRY

    ComponentInfo {
        .id = ComponentId::BLOCKADE_SQUARES,
        .calculateScore = components::blockadeSquaresScore,
        .gatherEvidence = components::blockadeSquaresEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::PINS,
        .calculateScore = components::pinsScore,
        .gatherEvidence = components::pinsEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::X_RAY_ATTACKS,
        .calculateScore = components::xRayAttacksScore,
        .gatherEvidence = components::xRayAttacksEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::LONG_DIAGONALS,
        .calculateScore = components::longDiagonalsScore,
        .gatherEvidence = components::longDiagonalsEvidence,
        .scope = ~Bitboard{0}
    },
    ComponentInfo {
        .id = ComponentId::BATTERIES,
        .calculateScore = components::batteriesScore,
        .gatherEvidence = components::batteriesEvidence,
        .scope = ~Bitboard{0}
    },

    //MISC

    ComponentInfo {
        .id = ComponentId::RELATIVE_LEAD,
        .calculateScore = components::relativeLeadScore,
        .gatherEvidence = components::relativeLeadEvidence,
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
