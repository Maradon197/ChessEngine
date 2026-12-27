#include "PrincipleRegistry.hpp"

#include "EngineTypes.hpp"

PrincipleResults evaluateAllPrinciples(const ComponentResults& components) {
	PrincipleResults results;

	for (const PrincipleInfo& principle : PRINCIPLES) {
		results[principle.id] = principle.evaluate(components);
	}

	return results;
}
