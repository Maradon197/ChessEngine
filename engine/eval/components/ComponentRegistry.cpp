#include "ComponentRegistry.hpp"

#include "DataTypes.hpp"
#include "EngineTypes.hpp"

ComponentResults evaluateAllScores(const EvalContext& ctx) {
    ComponentResults results;

    for (const ComponentInfo& component : COMPONENTS) {
        results[component.id].score = component.calculateScore(ctx);
    }

    return results;
}

ComponentResults evaluateAllScoresWithEvidence(const EvalContext& ctx) {
    ComponentResults results = evaluateAllScores(ctx);

    for (const ComponentInfo& component : COMPONENTS) {
        results[component.id].evidence = component.gatherEvidence(ctx);
    }

    return results;
}
