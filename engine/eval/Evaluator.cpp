#include "Evaluator.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include "DataTypes.hpp"
#include "EngineTypes.hpp"
#include "Bitboard.hpp"
#include "AllRawValues.hpp"
#include "TunedWeights.hpp"
#include "PairTerms.hpp"

namespace {

	//piece-square tables from White's view (row 1 = rank 1). 
	//Value source: Trust me bro (I came up with these)
	//...
	//You should most definately not trust me
	//Note: this underestimates pawns about to promote;
	//		this makes the engine prefer pushing king pawns in general, 
	//		not when it actually makes sense;
	//		but im not fixing it, these boards are a goner nontheless
	constexpr int PAWN_PST[64] = {
		   0,   0,   0,   0,   0,   0,   0,   0,
		   5,   5,   5,   0,   0,   5,   5,   5,
		   5,   5,   0,  10,  10,   0,   5,   5,
		  20,  10,  30,  35,  35,  30,  10,  20,
		  25,  20,  25,  30,  30,  25,  20,  25,
		  30,  30,  40,  40,  40,  40,  30,  30,
		  40,  50,  50,  50,  50,  50,  50,  40,
		   0,   0,   0,   0,   0,   0,   0,   0 };

	constexpr int KNIGHT_PST[64] = {
		 -50,   0, -30, -30, -30, -30,   0, -50,
		 -30, -20, -20, -10, -10, -20, -20, -30,
		 -30,  25,  30,  10,  10,  30,  25, -30,
		 -20,  20,  25,  30,  30,  25,  20, -20,
		 -20,  20,  20,  25,  25,  20,  20, -20,
		 -30,  15,  15,  20,  20,  15,  15, -30,
		 -30,   0,   0,   5,   5,   0,   0, -30,
		 -50, -30, -30, -30, -30, -30, -30, -50 };

	constexpr int BISHOP_PST[64] = {
		 -10, -20,   0, -10, -10,   0, -20, -10,
		   0,  30,  15,  20,  20,  15,  30,   0,
		  20,  25,  15,  10,  10,  15,  25,  20,
		  10,  20,  30,  10,  10,  30,  20,  10,
		  10,  25,  20,  20,  20,  20,  25,  10,
		  10,  15,  15,  15,  15,  15,  15,  10,
		   0,  10,  10,  10,  10,  10,  10,   0,
		 -10, -20,   0, -10, -10,   0, -20, -10 };

	constexpr int ROOK_PST[64] = {
		   0,  10,  20,  35,  35,  20,  10,   0,
		 -20, -10,   5,  15,  15,   5, -10, -20,
		  10,  10,   0,  20,  20,   0,  10,  10,
		   0,   0,   0,   0,   0,   0,   0,   0,
		   0,   0,   0,   0,   0,   0,   0,   0,
		   0,   0,   0,   0,   0,   0,   0,   0,
		  15,  15,  15,  25,  25,  15,  15,  15,
		 -20, -10,   0,  15,  15,   0, -10, -20 };

	constexpr int QUEEN_PST[64] = {};

	constexpr int KING_MID_PST[64] = {	//castle! only king safety signal for now
		  20,  60,  20, -20,   0, -30,  60,  40,
		 -20, -20, -20, -20, -20, -20, -20, -20,
		 -30, -30, -30, -30, -30, -30, -30, -30,
		 -40, -40, -40, -40, -40, -40, -40, -40,
		 -50, -50, -50, -50, -50, -50, -50, -50,
		 -60, -60, -60, -60, -60, -60, -60, -60,
		 -60, -60, -60, -60, -60, -60, -60, -60,
		 -60, -60, -60, -60, -60, -60, -60, -60 };

	constexpr int KING_END_PST[64] = {	//walk to the center
		 -30, -25, -20, -15, -15, -20, -25, -30,
		 -15, -10,  -5,   0,   0,  -5, -10, -15,
		   0,   5,  10,  15,  15,  10,   5,   0,
		   0,  10,  20,  30,  30,  20,  10,   0,
		   0,  10,  20,  30,  30,  20,  10,   0,
		   0,   5,  10,  15,  15,  10,   5,   0,
		 -15, -10,  -5,   0,   0,  -5, -10, -15,
		 -30, -25, -20, -15, -15, -20, -25, -30 };

	constexpr const int* PST[5] = { PAWN_PST, KNIGHT_PST, BISHOP_PST, ROOK_PST, QUEEN_PST };

	//offset comes from boards being uneven in evaluation
	constexpr int PST_OFFSET[5] = { 24, -6, 9, 5, 0 };

	constexpr int PHASE_WEIGHT[6] = { 0, 1, 1, 2, 4, 0 };	//24 = all pieces on board = pure middlegame
	constexpr int BISHOP_PAIR_BONUS = 30;

	//TUNED_COMPONENTS as two flat rows in the layout of AllRawValues, in 1/100 centipawns:
	//whole numbers give the compiler room to calculate many of them at once (float sums have a fixed order)
	struct WeightRows {
		std::array<std::int16_t, RAW_VALUES_PER_SIDE> middlegame{};
		std::array<std::int16_t, RAW_VALUES_PER_SIDE> endgame{};
	};

	constexpr std::int32_t toHundredths(float weight) {
		return static_cast<std::int32_t>(weight * 100.0f + (weight < 0.0f ? -0.5f : 0.5f));
	}

	//16 bits are twice as fast as 32, but only fit weights up to +-327 centipawns
	constexpr std::int16_t toRowWeight(float weight) {
		if (weight > 327.0f || weight < -327.0f) throw "tuned weight too big for WeightRows, use std::int32_t there";	//= compile error
		return static_cast<std::int16_t>(toHundredths(weight));
	}

	constexpr WeightRows WEIGHT_ROWS = [] {
		WeightRows rows;	//components that are not tuned keep weight 0
		for (const TunedComponent& tuned : TUNED_COMPONENTS) {
			const std::size_t id = static_cast<std::size_t>(tuned.id);
			for (std::size_t i = 0; i < RAW_VALUE_COUNTS[id]; ++i) {
				rows.middlegame[RAW_VALUE_OFFSETS[id] + i] = toRowWeight(tuned.weights[i].middlegame);
				rows.endgame[RAW_VALUE_OFFSETS[id] + i] = toRowWeight(tuned.weights[i].endgame);
			}
		}
		return rows;
	}();
}//!namespace

//TODO: Refactor components and principles with screenshots from example games, so they make more sense.

//@return: pawns (1.0 = one pawn) from the side to move's perspective
EvalValue Evaluator::overallScore(const Position& pos) {
	const Color us = pos.side_to_move;
	std::int32_t middlegame = 0, endgame = 0;	//1/100 centipawns
	int phase = 0;

	for (int type = PAWN; type <= QUEEN; ++type) {
		const int own = BB::popCount(pos.pieces[us][type]);
		const int enemy = BB::popCount(pos.pieces[!us][type]);
		middlegame += (own - enemy) * toHundredths(TUNED_MATERIAL[type].middlegame);
		endgame += (own - enemy) * toHundredths(TUNED_MATERIAL[type].endgame);
		phase += (own + enemy) * PHASE_WEIGHT[type];
	}

	AllRawValues raw;
	collectAllRawValues(pos, raw);
	const auto& own_values = raw.sides[us];
	const auto& enemy_values = raw.sides[!us];
	for (std::size_t i = 0; i < RAW_VALUES_PER_SIDE; ++i) {
		const std::int16_t difference = static_cast<std::int16_t>(own_values[i] - enemy_values[i]);
		middlegame += difference * WEIGHT_ROWS.middlegame[i];
		endgame += difference * WEIGHT_ROWS.endgame[i];
	}
	pairs::addAll(own_values, enemy_values, middlegame, endgame);

	const float middlegame_share = std::min(phase, 24) / 24.0f;	//promotions can push the phase above 24
	const float centipawns = TUNED_TEMPO
		+ (middlegame * middlegame_share + endgame * (1.0f - middlegame_share)) / 100.0f;
	return std::round(centipawns) / 100.0f;
}

//@return: pawns (1.0 = one pawn!) from the side to move's perspective, so negamax can use it directly
float Evaluator::weightedMaterial(const Position& pos) {
	int score[2] = { 0, 0 };		//W, B
	int kingMid[2] = { 0, 0 }, kingEnd[2] = { 0, 0 };
	int phase = 0;

	for (int color = WHITE; color <= BLACK; ++color) {
		for (int type = PAWN; type <= KING; ++type) {
			Bitboard bb = pos.pieces[color][type];
			phase += PHASE_WEIGHT[type] * BB::popCount(bb);
			while (bb) {
				Square sq = BB::getSquareFromOneSquareBitboard(BB::getLSBSquareBitboard(bb));
				bb &= bb - 1;
				if (color == BLACK) sq ^= 56;	//mirror rank so black can use the tables as well
				if (type == KING) { kingMid[color] = KING_MID_PST[sq]; kingEnd[color] = KING_END_PST[sq]; continue; }
				score[color] += MATERIAL[type] + PST[type][sq] - PST_OFFSET[type];
			}
		}
		if (BB::popCount(pos.pieces[color][BISHOP]) >= 2) score[color] += BISHOP_PAIR_BONUS;
	}

	//taper king between "hide" and "centralize" as pieces come off the board
	if (phase > 24) phase = 24;
	for (int color = WHITE; color <= BLACK; ++color)
		score[color] += (kingMid[color] * phase + kingEnd[color] * (24 - phase)) / 24;

	const int whiteView = score[WHITE] - score[BLACK];
	const int stmView = pos.side_to_move == WHITE ? whiteView : -whiteView;
	return (EvalValue) stmView / 100.0f;
}
