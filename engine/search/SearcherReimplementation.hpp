#ifndef INCLUDED__CHESS_ENGINE__STRESSED_RHEA_HPP
#define INCLUDED__CHESS_ENGINE__STRESSED_RHEA_HPP

//Why is this inclusion guard called "stressed rhea"?
//---------------------------------------------------
//	I want to give the engine some name with "Rhea" in it.
//	While writing the (highly performance critical) code here,
//	I often pictured a Rhea frantically trying to process as much
//	code as possible as quickly as possible, scrambling to find
//	a move that doesn't lose.
//	...
//	In my imagination, the rhea wasn't too happy.

//	(and calling my search class "stressed rhea" as a whole wouldn't
//	 have been too good for readability and navigatability, especially
//	 when *you* are reading the code and not me.)
//	Enjoy!
#include <optional>
#include <atomic>

#include "DataTypes.hpp"

struct SearchLimits {
	static constexpr int ITERATIVE_DEEPENING = 64;
	static constexpr int MAX_DEPTH = ITERATIVE_DEEPENING;
	static constexpr uint64_t NO_SEARCH_NODE_LIMIT = 0;
	static constexpr int64_t NO_SEARCH_TIME_LIMIT = 0;

	static constexpr EvalValue MATE = -1000.0f;
	static constexpr EvalValue MINUS_INFINITY = -1001.0f;
	static constexpr EvalValue PLUS_INFINITY = 1001.0f;

	int64_t timeMs = NO_SEARCH_TIME_LIMIT;
	uint64_t maxNodes = NO_SEARCH_NODE_LIMIT;

	static constexpr int MAX_QUIESCENCE_DEPTH = MAX_DEPTH;
	static constexpr int DEFAULT_QUIESCENCE_DEPTH = 2;
	static constexpr EvalValue NOISY_MOVE_MINIMUM_DELTA = 0.51f;
};

struct SearchInfo {
	int remainingDepth;
	int currentDepth;

	EvalValue minGuaranteedScore;	//alpha
	EvalValue maxGuaranteedScore;	//beta
	std::optional<EvalValue> quiescenceEval;
};

struct SearchResult {
	Move bestMove = 0;
	EvalValue evaluation = SearchLimits::MINUS_INFINITY;
	int calculatedDepth = 0;
	std::vector<Move> previousPV;
};

class Searcher {

private:
	std::atomic<bool> stopSearchFlag{ false };
	static constexpr int MAX_PLIES = SearchLimits::MAX_DEPTH + 1;
	Move pvTable[MAX_PLIES][MAX_PLIES] = {};

	//Move ordering
	int moveOrderScore(Move m, const Position& pos, int ply);
	void orderMoves(MoveList& m, const Position& pos, int ply);
	void rememberQuietCutoff(Move m, int ply, int remaining_depth, Color side);

	bool shouldStop();
	void storePv(int ply, Move m);


	bool searchRoot(MoveList& root_moves, EvalValue root_scores[], 
		int depth, SearchResult& out);

};

#endif //!INCLUDED__CHESS_ENGINE__STRESSED_RHEA_HPP
