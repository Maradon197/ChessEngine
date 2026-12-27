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

std::vector<int> collectRawValues(const EvalContext& ctx) {
    std::vector<int> row;

    for (const ComponentInfo& component : COMPONENTS) {
        const RawValues raw = component.gatherRawValues(ctx);
        row.insert(row.end(), raw.own.begin(), raw.own.begin() + raw.count);
        if (component.isSigned)
            row.insert(row.end(), raw.enemy.begin(), raw.enemy.begin() + raw.count);
    }

    return row;
}
