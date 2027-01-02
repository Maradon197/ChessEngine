#ifndef INCLUDED__CHESS_ENGINE__PAIR_TERMS_HPP
#define INCLUDED__CHESS_ENGINE__PAIR_TERMS_HPP

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "EngineTypes.hpp"
#include "AllRawValues.hpp"
#include "TunedWeights.hpp"

//Claude-written: pair terms. What a component is worth can depend on what else is going on (attackers + queen, ...),
//so TUNED_PAIRS gives weights to products of two components (or small groups of them, see INPUTS):
//	SAME_SIDE:	my A * my B		- their A * their B
//	VERSUS:		my A * their B	- their A * my B
//Swapping the sides flips the sign of both. A product is just another number with a weight, so Texel tuning works as before.
//The loops over the tables are unrolled by the compiler (templates), nothing gets looked up while searching.
//Floats, because the CPU can do two float multiplications per cycle, but only one with whole numbers

namespace pairs {
	constexpr int NO_MAX = 0;

	struct Part {
		ComponentId component = ComponentId::COUNT;
		std::array<int, MAX_RAW_VALUES> factors{};
	};

	//A pair needs ONE number per side for each of its two halves: the raw values of one component (or two related ones)
	//times these factors, added up
	struct PairInput {
		PairInputId id{};
		std::array<Part, 2> parts{};
		int max = NO_MAX;
	};

	constexpr auto INPUTS = std::to_array<PairInput>({
		{ PairInputId::KING_HARASSERS, { { { ComponentId::KING_HARASSERS, { 1, 1, 1, 1 } } } } },
		{ PairInputId::KING_CENTRALITY, { { { ComponentId::KING_CENTRALITY, { 1, 1 } } } } },
		{ PairInputId::PAWNS_IN_FRONT_OF_KING, { { { ComponentId::PAWNS_IN_FRONT_OF_KING, { 2, 1 } } } } },
		{ PairInputId::KING_CAN_CASTLE, { { { ComponentId::KING_CAN_CASTLE, { 1, 1, 0, 0 } } } }, 1 },
		{ PairInputId::KING_ATTACKERS, { { { ComponentId::KING_ATTACKERS, { 1, 0 } } } } },
		{ PairInputId::ATTACKER_DISTANCE, { { { ComponentId::ATTACKER_DISTANCE, { 4, 3, 2, 1 } } } } },
		{ PairInputId::PAWN_STORM_STRENGTH, { { { ComponentId::PAWN_STORM_STRENGTH, { 1, 2, 3, 4 } } } } },
		{ PairInputId::SAFE_CHECKS, { { { ComponentId::SAFE_CHECKS, { 1, 1, 1, 1 } } } }, 6 },
		{ PairInputId::PASSED_PAWN_ADVANCEMENT, { { { ComponentId::PASSED_PAWN_ADVANCEMENT, { 0, 0, 1, 2, 4, 6 } } } } },
		{ PairInputId::ROOK_MOBILITY, { { { ComponentId::ROOK_MOBILITY, { 0, 1, 0 } } } } },
		{ PairInputId::BLOCKADE_SQUARES, { { { ComponentId::BLOCKADE_SQUARES, { 1, 1, 1, 1, 1 } } } } },
		{ PairInputId::QUEEN_ON_BOARD, { { { ComponentId::QUEEN_ON_BOARD, { 1 } } } } },
		{ PairInputId::FILES_AT_KING, { { { ComponentId::OPEN_FILES_AT_KING, { 2, 2 } }, { ComponentId::SEMI_OPEN_FILES_AT_KING, { 1, 1 } } } } },
		{ PairInputId::MINOR_MOBILITY, { { { ComponentId::KNIGHT_MOBILITY, { 0, 1, 0 } }, { ComponentId::BISHOP_MOBILITY, { 0, 1, 0 } } } } },
		{ PairInputId::ALL_THREATS, { { { ComponentId::THREATS_MVV_LVA, { 1, 1, 1, 1, 1, 1, 1 } }, { ComponentId::PAWN_HARASSMENT, { 1, 1, 1, 1 } } } }, 5 },
	});

	using Values = std::array<float, INPUTS.size()>;

	//@return: position in INPUTS. Used at compile time only, an id without an entry is a compile error
	consteval std::size_t indexOf(PairInputId id) {
		for (std::size_t i = 0; i < INPUTS.size(); ++i)
			if (INPUTS[i].id == id) return i;
		throw "this PairInputId needs an entry in INPUTS";
	}

	template <std::size_t INPUT, std::size_t PART, typename Row, std::size_t... I>
	inline int valueOfPart(const Row& raw_values, std::index_sequence<I...>) {
		constexpr Part part = INPUTS[INPUT].parts[PART];
		constexpr std::size_t offset = RAW_VALUE_OFFSETS[static_cast<std::size_t>(part.component)];
		return ((raw_values[offset + I] * part.factors[I]) + ...);
	}

	template <std::size_t INPUT, std::size_t PART, typename Row>
	inline int valueOfPart(const Row& raw_values) {
		constexpr ComponentId component = INPUTS[INPUT].parts[PART].component;
		if constexpr (component == ComponentId::COUNT) return 0;	//no second part
		else return valueOfPart<INPUT, PART>(raw_values, std::make_index_sequence<RAW_VALUE_COUNTS[static_cast<std::size_t>(component)]>{});
	}

	template <std::size_t INPUT, typename Row>
	inline float valueOf(const Row& raw_values) {
		constexpr int max = INPUTS[INPUT].max;
		const int sum = valueOfPart<INPUT, 0>(raw_values) + valueOfPart<INPUT, 1>(raw_values);
		return static_cast<float>(max != NO_MAX ? std::min(sum, max) : sum);
	}

	template <typename Row, std::size_t... INPUT>
	inline Values collectValues(const Row& raw_values, std::index_sequence<INPUT...>) {
		return { valueOf<INPUT>(raw_values)... };
	}

	//in 1/100 centipawns. Four sums at once: each addition would otherwise have to wait for the previous one
	struct Sums {
		float middlegame[4]{};
		float endgame[4]{};
	};

	template <std::size_t PAIR>
	inline void addPair(const Values& own, const Values& enemy, Sums& sums) {
		constexpr TunedPair pair = TUNED_PAIRS[PAIR];
		constexpr std::size_t a = indexOf(pair.a), b = indexOf(pair.b);
		constexpr float middlegame_weight = pair.weight.middlegame * 100.0f, endgame_weight = pair.weight.endgame * 100.0f;

		const float difference = pair.type == PairType::SAME_SIDE
			? own[a] * own[b] - enemy[a] * enemy[b]
			: own[a] * enemy[b] - enemy[a] * own[b];
		sums.middlegame[PAIR % 4] += difference * middlegame_weight;
		sums.endgame[PAIR % 4] += difference * endgame_weight;
	}

	//adds all pairs to the scores (1/100 centipawns)
	template <typename Row>
	inline void addAll(const Row& own_raw_values, const Row& enemy_raw_values, std::int32_t& middlegame, std::int32_t& endgame) {
		constexpr auto all_inputs = std::make_index_sequence<INPUTS.size()>{};
		const Values own = collectValues(own_raw_values, all_inputs), enemy = collectValues(enemy_raw_values, all_inputs);

		Sums sums;
		[&]<std::size_t... PAIR>(std::index_sequence<PAIR...>) {
			(addPair<PAIR>(own, enemy, sums), ...);
		}(std::make_index_sequence<TUNED_PAIRS.size()>{});
		middlegame += static_cast<std::int32_t>(sums.middlegame[0] + sums.middlegame[1] + sums.middlegame[2] + sums.middlegame[3]);
		endgame += static_cast<std::int32_t>(sums.endgame[0] + sums.endgame[1] + sums.endgame[2] + sums.endgame[3]);
	}
}//!namespace pairs

#endif //!INCLUDED__CHESS_ENGINE__PAIR_TERMS_HPP
