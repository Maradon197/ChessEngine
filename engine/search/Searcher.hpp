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
#include <algorithm>
#include <atomic>
#include <vector>
#include <chrono>

#include "EngineTypes.hpp"
#include "DataTypes.hpp"
#include "BoardState.hpp"
#include "LegalMoveGenerator.hpp"
#include "Evaluator.hpp"
#include "TranspositionTable.hpp"

class SearchObserver;

struct SearchLimits {
	//no search, not even iterative, should go beyond this 
	// -> signal value for iterative search and general limit in one value
	static constexpr int ITERATIVE_DEEPENING = 128;	
	static constexpr uint64_t NO_SEARCH_NODE_LIMIT = 0;
	static constexpr int64_t NO_SEARCH_TIME_LIMIT = 0;

	static constexpr EvalValue MATE = -1000.0f;
	static constexpr EvalValue MINUS_INFINITY = -1001.0f;
	static constexpr EvalValue PLUS_INFINITY = 1001.0f;
	
	static constexpr int MAX_DEPTH = ITERATIVE_DEEPENING;
	int64_t timeMs = NO_SEARCH_TIME_LIMIT;
	uint64_t maxNodes = NO_SEARCH_NODE_LIMIT;

	static constexpr int MAX_QUIESCENCE_DEPTH = MAX_DEPTH;
	static constexpr int DEFAULT_QUIESCENCE_DEPTH = 3;
	static constexpr EvalValue NOISY_MOVE_MINIMUM_DELTA = 0.51f;
};


struct SearchInfo {
	int remainingDepth;
	int currentDepth;

	EvalValue minGuaranteedScore;	//alpha
	EvalValue mostAllowedScore;		//beta
	std::optional<EvalValue> quiescenceEval;
};

struct SearchResult {
	Move bestMove = 0;
	EvalValue evaluation = SearchLimits::MINUS_INFINITY;
	int calculatedDepth = 0;
	std::vector<Move> previousPrincipalVariation;
};

class Searcher {
private:
	//ply: for the killer moves, NO_KILLER_PLY where there are none (quiescence)
	int moveOrderScore(Move m, const Position& pos, int ply);
	void scoreMoves(const MoveList& list, const Position& pos, int ply, int scores[]);
	void orderMoves(MoveList& list, const Position& pos, int ply);
	void rememberQuietCutoff(Move m, int ply, int remaining_depth, Color side);

	bool shouldStop();
	void storePv(int ply, Move m);
	bool searchRootIteration(MoveList& root_moves, EvalValue root_scores[], int depth, SearchResult& out);

	std::atomic<bool> stopSearchFlag{ false };	//from outside (GUI thread): stays set until clearStopSearchFlag()
	bool stopped = false;						
	static constexpr int MAX_PLIES = SearchLimits::MAX_DEPTH + 1;
	Move pvTable[MAX_PLIES][MAX_PLIES] = {};		//TODO: proper hashing so this monster can go
	int pvLength[MAX_PLIES] = {};
	Move previousPv[MAX_PLIES] = {};

	std::vector<Move> skippedRootMoves;		//only filled during searchAlternatives

	int previousPvLength = 0;
	bool followingPv = false;

	//quiet moves that caused a beta cutoff, two per ply: sibling positions tend to get refuted by the same move
	Move killerMoves[MAX_PLIES][2] = {};
	//[side][from][to]: how much a quiet move caused cutoffs in this search, weighted by remaining depth squared
	int historyScores[2][64][64] = {};

	TranspositionTable tt;

	std::chrono::steady_clock::time_point deadline;
	bool hasDeadline = false;
	uint64_t nodeCount = 0;

	SearchObserver* observer = nullptr;
	int maxQuiescenceDepth = SearchLimits::DEFAULT_QUIESCENCE_DEPTH;
	SearchLimits limits;
	BoardState board;
	LegalMoveGenerator generator;
	Evaluator evaluator;
	EvalValue recursiveSearch(SearchInfo current_info);
	EvalValue quiescenceRecursiveSearch(SearchInfo current_info);
	EvalValue searchChild(const SearchInfo& parent, bool first_move, int reduction);	//PVS + LMR around recursiveSearch

public:
	//stopping from another thread: the running search returns its best result so far as soon as possible,
	//and every later searchPosition stops right away too, until the flag is cleared again
	void setStopSearchFlag();
	void clearStopSearchFlag() { stopSearchFlag.store(false); }		//before starting a search that may be stopped
	bool isStopRequested() const { return stopSearchFlag.load(std::memory_order_relaxed); }
	bool wasStopped() const { return stopped; }						//the last searchPosition ended early (flag or time)

	void setObserver(SearchObserver* new_observer) { observer = new_observer; }
	void setMaxQuiescenceDepth(int depth) { maxQuiescenceDepth = std::clamp(depth, 0, SearchLimits::MAX_QUIESCENCE_DEPTH); }	//only set while not searching
	//depth: plies, or SearchLimits::ITERATIVE_DEEPENING to go on until stopped (max_time_ms or the flag)
	//max_time_ms: SearchLimits::NO_SEARCH_TIME_LIMIT or a time budget, the result is the deepest one found in time
	SearchResult searchPosition(BoardState& board, LegalMoveGenerator& gen,
		Evaluator& eval, int depth, int64_t max_time_ms);

	//the same search, but as if skipped_moves were not allowed in this position: skip the best move to get the second best
	//(only at the root, further down they count again). bestMove is 0 if no legal move is left
	SearchResult searchAlternatives(BoardState& board, LegalMoveGenerator& gen,
		Evaluator& eval, int depth, int64_t max_time_ms, const std::vector<Move>& skipped_moves);
};

#endif //!INCLUDED__CHESS_ENGINE__STRESSED_RHEA_HPP
