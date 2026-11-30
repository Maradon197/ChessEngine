#ifndef INCLUDED__FLIGHT_SCHOOL__INTERNAL_HPP
#define INCLUDED__FLIGHT_SCHOOL__INTERNAL_HPP

//shared by the checks, not part of the public interface (FlightSchool.hpp)

#include <atomic>
#include <chrono>
#include <memory>
#include <string_view>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "BoardState.hpp"
#include "DataTypes.hpp"
#include "SearchObserver.hpp"
#include "Searcher.hpp"

#include "FlightSchool.hpp"
#include "Positions.hpp"
#include "Results.hpp"

namespace flightschool {

//---------------------------------------------------------------- formatting
std::string formatCount(double value);			//"1.82M", "59.0k", "412"
std::string formatTime(double milliseconds);	//"18 µs", "2.85 ms", "1.30 s"
std::string formatNs(double nanoseconds);		//"84 ns", "1.3 µs"
std::string formatFixed(double value, int decimals);
std::string formatPercent(double fraction, int decimals = 1);	//0.123 -> "12.3%"
std::string slug(std::string_view text);		//"Kiwipete" -> "kiwipete", for metric ids

//---------------------------------------------------------------- timing
using Clock = std::chrono::steady_clock;
double millisecondsSince(Clock::time_point start);

//runs body until at least minMs passed (and at least once), returns the average nanoseconds per call
double nanosecondsPerCall(const std::function<void()>& body, double minMs = 40);

inline volatile std::uint64_t benchmarkSink = 0;	//results go here so the optimizer can't drop the work
inline void sink(std::uint64_t value) { benchmarkSink = benchmarkSink + value; }	//(+= on a volatile is deprecated)

//---------------------------------------------------------------- boards
BoardState boardFromFen(std::string_view fen);	//throws std::runtime_error for a broken FEN
std::uint64_t perft(BoardState& board, int depth);	//leaf nodes, legal moves only
std::optional<Move> findLegalMove(BoardState& board, std::string_view uci);
//positions from random games started in the library positions, reproducible through seed
std::vector<Position> randomPositions(int games, int maxPlies, unsigned seed);

//---------------------------------------------------------------- search probe
//Watches a search through the SearchObserver hook (no engine changes needed) and counts what happens.
//It is also the time limit: the searcher can't be stopped yet, so the probe throws SearchAborted out of
//enterNode once the deadline passes, that unwinds the whole search (the Searcher is thrown away afterwards)
struct SearchAborted {};

struct ProbeStats {
	std::uint64_t mainNodes = 0;		//moves entered above the horizon (remaining depth >= 0 after the move)
	std::uint64_t quiescenceNodes = 0;	//moves entered in quiescence
	std::uint64_t evaluations = 0;		//every node at or behind the horizon calls the evaluator exactly once
	std::uint64_t fullGenerations = 1;	//nodes above the horizon generate all pseudo-legal moves (the root counts)
	std::uint64_t mainInteriorNodes = 0, mainChildren = 0;	//nodes above the horizon that searched >= 1 move
	std::uint64_t quietInteriorNodes = 0, quietChildren = 0;	//the same in quiescence ("quiet" = qsearch)
	std::uint64_t mainCutoffs = 0, mainFirstMoveCutoffs = 0, mainCutoffIndexSum = 0;
	std::uint64_t qCutoffs = 0, qFirstMoveCutoffs = 0;
	std::uint64_t cutoffAtIndex[6] = {};	//main search: cutoff by the 1st, 2nd, ... 5th, 6th+ move
	int selDepth = 0;					//deepest ply reached, quiescence included
	int rootMoves = 0;
	int rootBestIndex = 0;				//1-based position of the final best move in the root's search order

	std::uint64_t totalNodes() const { return mainNodes + quiescenceNodes; }
};

class SearchProbe : public SearchObserver {
public:
	SearchProbe(int rootDepth, Clock::time_point deadline, std::atomic<bool>* cancel);
	void enterNode(Move move, const SearchInfo& child_info) override;
	void leaveNode(EvalValue score) override;
	const ProbeStats& getStats() const { return stats; }

private:
	struct Frame { int remaining; std::uint64_t children; EvalValue childAlpha; };
	std::vector<Frame> frames;
	ProbeStats stats;
	EvalValue rootBest = -1e9f;
	Clock::time_point deadline;
	std::atomic<bool>* cancel;
	std::uint32_t untilClockCheck = 1;
};

struct SearchRun {
	int depth = 0;
	bool completed = false;
	bool cancelled = false;
	double ms = 0;
	Move bestMove = 0;
	EvalValue score = 0;
	ProbeStats stats;
};

//one fixed-depth search with a fresh Searcher, aborted after capMs
SearchRun runSearch(const BoardState& board, int depth, int quiescenceDepth, long long capMs, std::atomic<bool>* cancel);

//---------------------------------------------------------------- context
struct SweepPosition {
	const TestPosition* position = nullptr;
	std::vector<SearchRun> runs;	//depth 1, 2, ... (the last one may be incomplete)
	std::string stopReason;
};

class Context {
public:
	Context(const Options& options, int checkCount);

	const Options& options;
	bool cancelled() const { return options.cancel && options.cancel->load(); }
	void report(const std::string& message);	//progress text inside the current check
	void beginCheck(int index, const std::string& title);

	//iterative depth sweep over the benchmark positions, shared by the search checks, computed once
	const std::vector<SweepPosition>& sweep();
	double evalNanoseconds();	//average cost of one Evaluator::overallScore call, measured once

private:
	int checkCount;
	int checkIndex = 0;
	std::string checkTitle;
	std::optional<std::vector<SweepPosition>> sweepCache;
	std::optional<double> evalNsCache;
};

//---------------------------------------------------------------- the checks
using CheckFunction = CheckResult (*)(Context&);

CheckResult checkPerft(Context&);
CheckResult checkPerftSpeed(Context&);
CheckResult checkMovegenComponents(Context&);
CheckResult checkCapturesOnly(Context&);
CheckResult checkMoveFlags(Context&);

CheckResult checkMakeUnmake(Context&);
CheckResult checkGameEnd(Context&);
CheckResult checkFenRoundTrip(Context&);

CheckResult checkEvalSpeed(Context&);
CheckResult checkEvalSymmetry(Context&);
CheckResult checkEvalSanity(Context&);
CheckResult checkPrinciples(Context&);

CheckResult checkSearchDepth(Context&);
CheckResult checkMoveOrdering(Context&);
CheckResult checkTreeShape(Context&);
CheckResult checkTimeSplit(Context&);
CheckResult checkDeterminism(Context&);

CheckResult checkTactics(Context&);
CheckResult checkMateScores(Context&);

} // !namespace flightschool

#endif
