#ifndef INCLUDED__CHESS_ENGINE__PRINCIPLE_HELPERS_HPP
#define INCLUDED__CHESS_ENGINE__PRINCIPLE_HELPERS_HPP

#include <algorithm>
#include <cassert>
#include <initializer_list>

#include "EngineTypes.hpp"
#include "ComponentRegistry.hpp"

namespace ph {
	//score: sum of weight * component score, clamped to [-100, 100]
	//evidence: the bitboards of every listed component, if they were calculated
	inline PrincipleResult weightedSum(const ComponentResults& components, std::initializer_list<ComponentWeight> weights) {
		PrincipleResult result;
		for (const ComponentWeight& entry : weights) {
			assert(COMPONENTS[static_cast<std::size_t>(entry.id)].isSigned);

			const ComponentResult& component = components[entry.id];
			result.score += entry.weight * component.score;
			if (component.evidence)
				result.evidence.push_back({ entry.id, *component.evidence });
		}
		result.score = std::clamp(result.score, -100.0f, 100.0f);
		return result;
	}
}

#endif //!INCLUDED__CHESS_ENGINE__PRINCIPLE_HELPERS_HPP
