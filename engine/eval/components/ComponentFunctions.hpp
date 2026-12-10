#ifndef INCLUDED__CHESS_ENGINE__COMPONENT_FUNCTIONS_HPP
#define INCLUDED__CHESS_ENGINE__COMPONENT_FUNCTIONS_HPP

#include "DataTypes.hpp"
#include "EngineTypes.hpp"

namespace components {
//KING

    //King Safety
    float kingHarassersScore(const EvalContext& ctx);
    Bitboard kingHarassersEvidence(const EvalContext& ctx); //Idea: store last context or smth?
}

#endif //!INCLUDED__CHESS_ENGINE__COMPONENT_FUNCTIONS_HPP