#pragma once
//eval_lab hooks. build.py inserts them into a private copy of the engine, never into the repo itself

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "DataTypes.hpp"
#include "Bitboard.hpp"
#include "AllRawValues.hpp"

//A plain Texel evaluation (tempo, material, raw values x weights) with weights from a file instead of TunedWeights.hpp.
//Same formula and speed as Evaluator::overallScore without pairs, so two weight sets can play in one program
class LabWeights {
private:
	float tempo = 0.0f;
	std::int32_t material[2][5]{};
	std::array<std::int16_t, RAW_VALUES_PER_SIDE> middlegame{}, endgame{};

	static std::int16_t hundredths(float weight) { return static_cast<std::int16_t>(std::lround(std::clamp(weight, -327.0f, 327.0f) * 100.0f)); }

public:
	//one "middlegame endgame" line each: tempo, 5 x material, every raw value. fit.py writes these files
	bool load(const char* path) {
		std::FILE* file = std::fopen(path, "r");
		if (!file) return false;
		bool complete = true;
		float a = 0.0f, b = 0.0f;
		const auto next = [&] { complete &= std::fscanf(file, "%f %f", &a, &b) == 2; };
		next();
		tempo = a;
		for (int type = 0; type < 5; ++type) {
			next();
			material[0][type] = std::lround(a * 100.0f);
			material[1][type] = std::lround(b * 100.0f);
		}
		for (std::size_t i = 0; i < RAW_VALUES_PER_SIDE; ++i) {
			next();
			middlegame[i] = hundredths(a);
			endgame[i] = hundredths(b);
		}
		std::fclose(file);
		return complete;
	}

	float score(const Position& pos) const {
		constexpr int PHASE[5] = { 0, 1, 1, 2, 4 };
		const Color us = pos.side_to_move;
		std::int32_t mg = 0, eg = 0;
		int phase = 0;
		for (int type = PAWN; type <= QUEEN; ++type) {
			const int own = BB::popCount(pos.pieces[us][type]), enemy = BB::popCount(pos.pieces[!us][type]);
			mg += (own - enemy) * material[0][type];
			eg += (own - enemy) * material[1][type];
			phase += (own + enemy) * PHASE[type];
		}
		AllRawValues raw;
		collectAllRawValues(pos, raw);
		const auto& own = raw.sides[us];
		const auto& enemy = raw.sides[!us];
		for (std::size_t i = 0; i < RAW_VALUES_PER_SIDE; ++i) {
			const std::int16_t difference = static_cast<std::int16_t>(own[i] - enemy[i]);
			mg += difference * middlegame[i];
			eg += difference * endgame[i];
		}
		const float share = std::min(phase, 24) / 24.0f;
		return std::round(tempo + (mg * share + eg * (1.0f - share)) / 100.0f) / 100.0f;
	}
};

extern thread_local const LabWeights* LAB_WEIGHTS;				//nullptr: the engine's own evaluation
extern thread_local void (*LAB_ON_EVAL)(const Position&);		//called for every quiescence node
extern thread_local std::size_t LAB_TT_MB;						//0: the engine's own size
