#ifndef INCLULDED__CHESS_ENGINE__COMPONENTS_HPP
#define INCLULDED__CHESS_ENGINE__COMPONENTS_HPP

#include <array>
#include <cstddef>

#include "DataTypes.hpp"
#include "EngineTypes.hpp"

#include "ComponentFunctions.hpp"

std::array<float, size_t(ComponentId::COUNT)> evaluateAllScores(const EvalContext& ctx);
std::array<ComponentInfo, size_t(ComponentId::COUNT)> evaluateAllScoresWithEvidence(const EvalContext& ctx);

inline constexpr std::array COMPONENTS = {
    //TODO: component declarations and function references
}

#endif //!INCLULDED__CHESS_ENGINE__COMPONENTS_HPP