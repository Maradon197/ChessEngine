#include "InsightBuilder.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ComponentRegistry.hpp"
#include "PrincipleRegistry.hpp"

namespace {

//a principle's components in their order; away from the green and red of the changes and the board's own arrow colors
constexpr std::array<ColorValue, 5> COMPONENT_COLORS = {0xFF22B8F0, 0xFF8E4DF2, 0xFFFF5FB0, 0xFF1DD3A7, 0xFFF4F4F4};

ColorValue getComponentColor(std::size_t index) {
	return COMPONENT_COLORS[index % COMPONENT_COLORS.size()];
}

//the enum's own name ("PINS"), cut out of the compiler's name for this function: no list to keep up to date
template <ComponentId ID>
constexpr std::string_view getEnumName() {
#ifdef _MSC_VER
	constexpr std::string_view signature = __FUNCSIG__;
#else
	constexpr std::string_view signature = __PRETTY_FUNCTION__;
#endif
	constexpr std::string_view prefix = "ComponentId::";
	constexpr std::size_t start = signature.rfind(prefix) + prefix.size();
	constexpr std::size_t end = signature.find_first_of(">];,", start);
	return signature.substr(start, end - start);
}

template <std::size_t... INDICES>
constexpr std::array<std::string_view, sizeof...(INDICES)> makeComponentNames(std::index_sequence<INDICES...>) {
	return {getEnumName<static_cast<ComponentId>(INDICES)>()...};
}

constexpr auto COMPONENT_NAMES = makeComponentNames(std::make_index_sequence<static_cast<std::size_t>(ComponentId::COUNT)>{});
static_assert(COMPONENT_NAMES.front() == "KING_HARASSERS");

//whole numbers first and the difference afterwards, so value and change always add up on screen
int getValue(float score, const PositionScores& scores, Color side) {
	return static_cast<int>(std::lround(scores.sideToMove == side ? score : -score));
}

struct Candidate {
	const PrincipleInfo* info = nullptr;
	int value = 0;
	int other = 0;
};

//the principles furthest from 0 on one side (sign 1: helping, -1: hurting), strongest first
template <typename GetValue>
std::vector<const Candidate*> findStrongest(const std::vector<Candidate>& candidates, int sign, GetValue getCandidateValue) {
	std::vector<const Candidate*> strongest;
	for (const Candidate& candidate : candidates) {
		if (sign * getCandidateValue(candidate) > 0) strongest.push_back(&candidate);
	}
	std::stable_sort(strongest.begin(), strongest.end(), [&](const Candidate* first, const Candidate* second) {
		return sign * getCandidateValue(*first) > sign * getCandidateValue(*second);
	});
	if (strongest.size() > INSIGHT_LIST_SIZE) strongest.resize(INSIGHT_LIST_SIZE);
	return strongest;
}

} // !namespace

PositionScores scorePosition(const Position& position) {
	PositionScores scores;
	scores.components = evaluateAllScoresWithEvidence(EvalContext{position});
	scores.principles = evaluateAllPrinciples(scores.components);
	scores.sideToMove = position.side_to_move;
	return scores;
}

PositionalInsights buildInsights(const PositionScores& current, const PositionScores* other, bool otherIsEarlier,
	const EnabledPrinciples& enabled, Color side) {
	std::vector<Candidate> candidates;
	for (const PrincipleInfo& info : PRINCIPLES) {
		if (!enabled[static_cast<std::size_t>(info.id)]) continue;
		const int value = getValue(current.principles[info.id].score, current, side);
		candidates.push_back({&info, value, other ? getValue(other->principles[info.id].score, *other, side) : value});
	}

	const auto now = [](const Candidate& candidate) { return candidate.value; };
	const auto then = [](const Candidate& candidate) { return candidate.other; };
	const std::vector<const Candidate*> strengths = findStrongest(candidates, 1, now);
	const std::vector<const Candidate*> weaknesses = findStrongest(candidates, -1, now);
	const std::vector<const Candidate*> otherStrengths = findStrongest(candidates, 1, then);
	const std::vector<const Candidate*> otherWeaknesses = findStrongest(candidates, -1, then);
	const auto contains = [](const std::vector<const Candidate*>& list, const Candidate* candidate) {
		return std::find(list.begin(), list.end(), candidate) != list.end();
	};

	const auto makeInsight = [&](const Candidate* candidate) {
		Insight insight;
		insight.id = candidate->info->id;
		insight.title = std::string(candidate->info->title);
		insight.description = std::string(candidate->info->description);
		insight.value = candidate->value;
		insight.change = otherIsEarlier ? candidate->value - candidate->other : candidate->other - candidate->value;

		//a principle that switches sides leaves one list and enters the other: that counts as entering
		const bool nowFor = contains(strengths, candidate), nowAgainst = contains(weaknesses, candidate);
		const bool thenFor = contains(otherStrengths, candidate), thenAgainst = contains(otherWeaknesses, candidate);
		const bool entersNow = (nowFor && !thenFor) || (nowAgainst && !thenAgainst);
		const bool entersThen = (thenFor && !nowFor) || (thenAgainst && !nowAgainst);
		insight.enters = otherIsEarlier ? entersNow : entersThen;
		insight.leaves = !insight.enters && (otherIsEarlier ? entersThen : entersNow);

		const std::vector<PrincipleEvidence>& evidence = current.principles[insight.id].evidence;
		for (std::size_t index = 0; index < evidence.size(); ++index) {
			const ComponentId id = evidence[index].component;
			InsightComponent component;
			component.id = id;
			component.name = std::string(COMPONENT_NAMES[static_cast<std::size_t>(id)]);
			component.color = getComponentColor(index);
			component.value = getValue(current.components[id].score, current, side);
			if (other) {
				const int otherValue = getValue(other->components[id].score, *other, side);
				component.change = otherIsEarlier ? component.value - otherValue : otherValue - component.value;
			}
			insight.components.push_back(std::move(component));
		}
		return insight;
	};

	PositionalInsights insights;
	insights.side = side;
	insights.otherIsEarlier = otherIsEarlier;
	for (const Candidate* candidate : strengths) insights.strengths.push_back(makeInsight(candidate));
	for (const Candidate* candidate : weaknesses) insights.weaknesses.push_back(makeInsight(candidate));

	std::vector<const Candidate*> changed;
	for (const Candidate& candidate : candidates) {
		if (candidate.value != candidate.other) changed.push_back(&candidate);
	}
	std::stable_sort(changed.begin(), changed.end(), [](const Candidate* first, const Candidate* second) {
		return std::abs(first->value - first->other) > std::abs(second->value - second->other);
	});
	if (changed.size() > INSIGHT_CHANGES_SIZE) changed.resize(INSIGHT_CHANGES_SIZE);
	for (const Candidate* candidate : changed) insights.changes.push_back(makeInsight(candidate));
	return insights;
}

Evidence buildEvidence(const PositionScores& scores, ComponentId component, ColorValue color) {
	Evidence evidence;
	evidence.color = color;
	const std::optional<EvidenceBitboards>& found = scores.components[component].evidence;
	if (!found) {
		return evidence;
	}
	for (Bitboard squares = found->ownSquares | found->enemySquares; squares != 0; squares &= squares - 1) {
		evidence.squares.emplace_back(static_cast<Square>(std::countr_zero(squares)));
	}
	for (const MoveList* moves : {&found->ownMoves, &found->enemyMoves}) {
		for (std::size_t index = 0; index < moves->count; ++index) {
			const Arrow arrow(moves->moves[index]);
			if (std::find(evidence.arrows.begin(), evidence.arrows.end(), arrow) == evidence.arrows.end()) {
				evidence.arrows.push_back(arrow);	//promotions come once per piece
			}
		}
	}
	return evidence;
}
