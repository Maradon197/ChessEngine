#include "ComponentRegistry.hpp"

#include <array>

#include "DataTypes.hpp"
#include "EngineTypes.hpp"

namespace { //This looks like unnecessary overhead, but I believe it may come in handy in future re-calc checks
    inline float evaluateScore(const EvalContext& ctx, std::size_t component_index) {
        return COMPONENTS[component_index].calculateScore(ctx);
    }

    inline EvidenceBitboards gatherEvidence(const EvalContext& ctx, std::size_t component_index) {
        return COMPONENTS[component_index].gatherEvidence(ctx);
    }
}

std::array<ComponentResult, size_t(ComponentId::COUNT)> evaluateAllScores (const EvalContext& ctx) {
    std::array<ComponentResult, size_t(ComponentId::COUNT)> results{};

    for(std::size_t i = 0; i < static_cast<std::size_t>(ComponentId::COUNT); ++i) {
		results[i].score = { evaluateScore(ctx, i) };
    }

    return results;
}

std::array<ComponentResult, size_t(ComponentId::COUNT)> evaluateAllWithEvidence (const EvalContext& ctx) {
    std::array<ComponentResult, size_t(ComponentId::COUNT)> results{};

    for(std::size_t i = 0; i < static_cast<std::size_t>(ComponentId::COUNT); ++i) {
        results[i] = {
            evaluateScore(ctx, i),
            gatherEvidence(ctx, i)
        };
    }

    return results;
}

