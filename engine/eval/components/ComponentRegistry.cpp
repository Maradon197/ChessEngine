#include "ComponentRegistry.hpp"

#include <array>

#include "DataTypes.hpp"
#include "EngineTypes.hpp"
std::array<float, size_t(ComponentId::COUNT)> evaluateAllScores (const EvalContext& ctx) {
    std::array<float, size_t(ComponentId::COUNT)> results{};

    //TODO: outsource this to a helper and call it from both evaluate functions
    for(std::size_t i = 0; i < static_cast<std::size_t>(ComponentId::COUNT); ++i) {
        results[i] = COMPONENTS[i].calculateScore(ctx);
    }

    return results;
}

//TODO: Use ComponentResult instead of info!
std::array<ComponentInfo, size_t(ComponentId::COUNT)> evaluateAllWithEvidence (const EvalContext& ctx) {
    std::array<ComponentInfo, size_t(ComponentId::COUNT)> results{};

    for(std::size_t i = 0; i < static_cast<std::size_t>(ComponentId::COUNT); ++i) {
        results[i] = {
            //TODO
        };
    }
}

