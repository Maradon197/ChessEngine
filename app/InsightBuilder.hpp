#ifndef INSIGHTBUILDER_HPP
#define INSIGHTBUILDER_HPP

#include <array>
#include <cstddef>

#include "DataTypes.hpp"
#include "EngineTypes.hpp"
#include "GuiTypes.hpp"

//what the "Positional insights" card shows: how many centipawns each component adds to the engine's evaluation, so its
//raw values times their Texel-tuned weights (TunedWeights.hpp). Components without a tuned weight never show up

struct PositionScores {
	Position position{};
	std::array<float, static_cast<std::size_t>(ComponentId::COUNT)> centipawns{};	//by ComponentId, from White's view
};

PositionScores scorePosition(const Position& position);

//other: the position to compare with, before the last move (earlier) or after a move that isn't played yet; null: none
//side: all values are from this side's view. The comparisons (which moves there are to choose from) stay empty
PositionalInsights buildInsights(const PositionScores& current, const PositionScores* other, bool otherIsEarlier, Color side);

//the squares and moves behind a component
Evidence buildEvidence(const PositionScores& scores, ComponentId component);

#endif
