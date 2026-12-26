#ifndef INSIGHTBUILDER_HPP
#define INSIGHTBUILDER_HPP

#include <array>
#include <cstddef>

#include "DataTypes.hpp"
#include "EngineTypes.hpp"
#include "GuiTypes.hpp"

//what the "Positional insights" card shows, straight from the values the principles return: nothing is searched,
//weighted or normalized here

using EnabledPrinciples = std::array<bool, static_cast<std::size_t>(PrincipleId::COUNT)>;

//everything the engine measures in one position, scores and evidence
struct PositionScores {
	ComponentResults components;
	PrincipleResults principles;
	Color sideToMove = WHITE;	//the scores are from this side's view
};

PositionScores scorePosition(const Position& position);

//other: the position to compare with, before the last move (earlier) or after a move that isn't played yet; null: none
//side: all values are from this side's view. The comparisons (which moves there are to choose from) stay empty
PositionalInsights buildInsights(const PositionScores& current, const PositionScores* other, bool otherIsEarlier,
	const EnabledPrinciples& enabled, Color side);

//the squares and moves behind a component
Evidence buildEvidence(const PositionScores& scores, ComponentId component, ColorValue color);

#endif
