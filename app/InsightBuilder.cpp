#include "InsightBuilder.hpp"

#include <algorithm>
#include <bit>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "AllRawValues.hpp"
#include "Bitboard.hpp"
#include "ComponentRegistry.hpp"
#include "TunedWeights.hpp"

namespace {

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

//"ROOK_ON_OPEN_FILE" -> "Rook on open file"
std::string getTitle(ComponentId id) {
	switch (id) {	//the few names that don't read well that way
		case ComponentId::THREATS_MVV_LVA: return "Threats";
		case ComponentId::C_AND_D_PAWNS: return "C and D pawns";
		case ComponentId::X_RAY_ATTACKS: return "X-ray attacks";
		case ComponentId::GOOD_BAD_BISHOP: return "Good/bad bishop";
		default: break;
	}
	std::string title(COMPONENT_NAMES[static_cast<std::size_t>(id)]);
	for (std::size_t index = 1; index < title.size(); ++index) {
		title[index] = title[index] == '_' ? ' ' : static_cast<char>(std::tolower(static_cast<unsigned char>(title[index])));
	}
	return title;
}

//how much the middlegame weights count, the rest is endgame. Has to stay the same as in Evaluator::overallScore
float getMiddlegameShare(const Position& position) {
	constexpr std::array<int, 6> PHASE_WEIGHT = {0, 1, 1, 2, 4, 0};	//by PieceType
	int phase = 0;
	for (std::size_t type = 0; type < PHASE_WEIGHT.size(); ++type) {
		phase += PHASE_WEIGHT[type] * (BB::popCount(position.pieces[WHITE][type]) + BB::popCount(position.pieces[BLACK][type]));
	}
	return std::min(phase, 24) / 24.0f;
}

//whole numbers first and the difference afterwards, so value and change always add up on screen
int getValue(const PositionScores& scores, ComponentId id, Color side) {
	const int value = static_cast<int>(std::lround(scores.centipawns[static_cast<std::size_t>(id)]));
	return side == WHITE ? value : -value;
}

struct Candidate {
	ComponentId id = ComponentId::COUNT;
	int value = 0;
	int other = 0;
};

//the components furthest from 0 on one side (sign 1: helping, -1: hurting), strongest first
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
	scores.position = position;
	AllRawValues raw;
	collectAllRawValues(position, raw);
	const float middlegameShare = getMiddlegameShare(position);
	for (const TunedComponent& tuned : TUNED_COMPONENTS) {
		const auto id = static_cast<std::size_t>(tuned.id);
		for (std::size_t index = 0; index < RAW_VALUE_COUNTS[id]; ++index) {
			const TunedWeight& weight = tuned.weights[index];
			const int difference = raw.get(WHITE, tuned.id, index) - raw.get(BLACK, tuned.id, index);
			scores.centipawns[id] += difference * (weight.middlegame * middlegameShare + weight.endgame * (1.0f - middlegameShare));
		}
	}
	return scores;
}

PositionalInsights buildInsights(const PositionScores& current, const PositionScores* other, bool otherIsEarlier, Color side) {
	std::vector<Candidate> candidates;
	for (const TunedComponent& tuned : TUNED_COMPONENTS) {
		const int value = getValue(current, tuned.id, side);
		candidates.push_back({tuned.id, value, other ? getValue(*other, tuned.id, side) : value});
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
		insight.id = candidate->id;
		insight.title = getTitle(candidate->id);
		insight.value = candidate->value;
		insight.change = otherIsEarlier ? candidate->value - candidate->other : candidate->other - candidate->value;

		//a component that switches sides leaves one list and enters the other: that counts as entering
		const bool nowFor = contains(strengths, candidate), nowAgainst = contains(weaknesses, candidate);
		const bool thenFor = contains(otherStrengths, candidate), thenAgainst = contains(otherWeaknesses, candidate);
		const bool entersNow = (nowFor && !thenFor) || (nowAgainst && !thenAgainst);
		const bool entersThen = (thenFor && !nowFor) || (thenAgainst && !nowAgainst);
		insight.enters = otherIsEarlier ? entersNow : entersThen;
		insight.leaves = !insight.enters && (otherIsEarlier ? entersThen : entersNow);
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

Evidence buildEvidence(const PositionScores& scores, ComponentId component) {
	Evidence evidence;
	evidence.color = INSIGHT_COLOR;
	const EvidenceBitboards found = COMPONENTS[static_cast<std::size_t>(component)].gatherEvidence(EvalContext{scores.position});
	for (Bitboard squares = found.ownSquares | found.enemySquares; squares != 0; squares &= squares - 1) {
		evidence.squares.emplace_back(static_cast<Square>(std::countr_zero(squares)));
	}
	for (const MoveList* moves : {&found.ownMoves, &found.enemyMoves}) {
		for (std::size_t index = 0; index < moves->count; ++index) {
			const Arrow arrow(moves->moves[index]);
			if (std::find(evidence.arrows.begin(), evidence.arrows.end(), arrow) == evidence.arrows.end()) {
				evidence.arrows.push_back(arrow);	//promotions come once per piece
			}
		}
	}
	return evidence;
}
