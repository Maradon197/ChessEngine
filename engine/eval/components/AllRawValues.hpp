#ifndef INCLUDED__CHESS_ENGINE__ALL_RAW_VALUES_HPP
#define INCLUDED__CHESS_ENGINE__ALL_RAW_VALUES_HPP

#include <array>
#include <cstddef>
#include <cstdint>

#include "DataTypes.hpp"
#include "EngineTypes.hpp"

//The raw values of ALL components at once, for the search. Same numbers as calling every gatherRawValues function,
//but the expensive part (who attacks what?) is only done once and shared by all components.
//
//Changed a ...Raw function? Then change collectAllRawValues too: Flight School's "Shared raw values" check compares them.

//how many raw values each component has per side, in the order of ComponentId
inline constexpr std::array<std::uint8_t, static_cast<std::size_t>(ComponentId::COUNT)> RAW_VALUE_COUNTS = {
	4, 2, 2, 2, 2, 1, 4,		//king safety
	2, 1, 4, 2, 4,				//attack pressure
	6, 1,						//king as a piece
	1, 1, 1, 2,					//development
	7, 4, 4,					//initiative
	5, 1, 1,					//space
	1, 1, 1, 1, 1, 2, 1, 4, 3,	//pawn structure
	1, 1, 1, 6, 2, 2, 1,		//pawn dynamics
	1, 3,						//knights
	1, 2, 1, 1, 3,				//bishops
	1, 1, 1, 1, 1, 3,			//rooks
	5, 3, 2, 2, 2,				//geometry
	1, 1						//misc
};

//where a component's values start in the row, one more entry for the end
inline constexpr auto RAW_VALUE_OFFSETS = [] {
	std::array<std::size_t, RAW_VALUE_COUNTS.size() + 1> offsets{};
	for (std::size_t i = 0; i < RAW_VALUE_COUNTS.size(); ++i) offsets[i + 1] = offsets[i] + RAW_VALUE_COUNTS[i];
	return offsets;
}();

inline constexpr std::size_t RAW_VALUES_PER_SIDE = RAW_VALUE_OFFSETS.back();

struct AllRawValues {
	//by color (NOT by side to move): one row with the values of all components
	std::array<std::array<std::int16_t, RAW_VALUES_PER_SIDE>, 2> sides;

	std::int16_t get(Color color, ComponentId id, std::size_t index) const {
		return sides[color][RAW_VALUE_OFFSETS[static_cast<std::size_t>(id)] + index];
	}
};

void collectAllRawValues(const Position& pos, AllRawValues& result);

#endif //!INCLUDED__CHESS_ENGINE__ALL_RAW_VALUES_HPP
