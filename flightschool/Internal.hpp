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
//
//Every search runs open-ended (SearchLimits::ITERATIVE_DEEPENING with the cap as the engine's own time limit), so the
//engine reports every iteration of its iterative deepening with beginIteration, not only the last one. A depth limit
//is the probe's job: when the iteration after it begins, the probe sets the searcher's stop flag and ignores the rest
//(the stopped iteration ends at its first node, nothing of it is searched). Cancelling works the same way.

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
	ProbeStats& operator+=(const ProbeStats& other);	//sums the counters; selDepth: the deeper one; root numbers: other's
};

//one iteration of the iterative deepening: a full tree from the root to its depth
struct IterationRecord {
	int depth = 0;
	bool completed = false;		//false: the cap or a cancel cut it off, its numbers only cover the part that was searched
	double startMs = 0;			//since the search started
	double endMs = 0;			//time to this depth, when completed
	ProbeStats stats;			//this iteration alone
	Move bestMove = 0;			//the best root move of this iteration (so far, if not completed)
	EvalValue score = 0;
	double ms() const { return endMs - startMs; }
};


class SearchProbe : public SearchObserver {
public:
	//searcher: the one being watched, its stop flag ends the search (nullptr: only counting, e.g. to time the probe)
	//keepGoing: asked after every complete iteration below maxDepth, false stops there (empty: always go on)
	SearchProbe(Searcher* searcher, int maxDepth, std::atomic<bool>* cancel, std::function<bool(const IterationRecord&)> keepGoing = {});
	void beginIteration(int depth) override;
	void enterNode(Move move, const SearchInfo& child_info) override;
	void leaveNode(EvalValue score) override;
	//after searchPosition returned: closes the iteration that was running (stopped: whether the searcher was)
	void finish(bool stopped);

	const std::vector<IterationRecord>& getIterations() const { return iterations; }
	bool stoppedByProbe() const { return depthLimitHit; }	//the depth limit or keepGoing ended the search, not the cap

private:
	void closeIteration(bool completed);
	double now() const;

	struct Frame { int remaining; std::uint64_t children; EvalValue childAlpha; Move move; };
	std::vector<Frame> frames;
	std::vector<IterationRecord> iterations;
	IterationRecord current;
	bool running = false;		//current is an open iteration
	bool ignoring = false;		//the probe stopped the search: what still comes in is the stopped iteration's first node
	bool depthLimitHit = false;
	EvalValue rootBest = -1e9f;
	Searcher* searcher;
	int maxDepth;
	std::atomic<bool>* cancel;
	std::function<bool(const IterationRecord&)> keepGoing;
	Clock::time_point start;
	std::uint32_t untilCancelCheck = 2048;
};

//one search with a fresh Searcher, as iterative deepening up to maxDepth, at most capMs long
struct SearchRun {
	int maxDepth = 0;
	bool completed = false;		//reached maxDepth (or a forced mate, or keepGoing said enough) within the cap
	bool cancelled = false;
	bool timedOut = false;		//the cap stopped it, iterations.back() is the unfinished one
	double ms = 0;				//the whole search
	Move bestMove = 0;			//what the engine answered (after a timeout: possibly from the unfinished iteration)
	EvalValue score = 0;
	std::vector<IterationRecord> iterations;	//depth 1, 2, ...; only the last one can be incomplete

	const IterationRecord* deepestComplete() const;	//nullptr: not even depth 1 finished
	const IterationRecord* completeAt(int depth) const;	//nullptr: not reached
	const IterationRecord* unfinished() const;	//the iteration the cap cut off, nullptr if none
	int depth() const { const IterationRecord* d = deepestComplete(); return d ? d->depth : 0; }
	ProbeStats totalStats() const;	//every iteration, the unfinished one too
};

SearchRun runSearch(const BoardState& board, int maxDepth, int quiescenceDepth, long long capMs, std::atomic<bool>* cancel,
	std::function<bool(const IterationRecord&)> keepGoing = {});

//---------------------------------------------------------------- context
struct SweepPosition {
	const TestPosition* position = nullptr;
	SearchRun run;	//one iterative deepening search up to the depth limit, within the cap
	std::string stopReason;
};

class Context {
public:
	Context(const Options& options, int checkCount);

	const Options& options;
	bool cancelled() const { return options.cancel && options.cancel->load(); }
	void report(const std::string& message);	//progress text inside the current check
	void beginCheck(int index, const std::string& title);

	//one iterative deepening search per benchmark position, shared by the search checks, computed once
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
CheckResult checkAllRawValues(Context&);
CheckResult checkPrinciples(Context&);

CheckResult checkSearchDepth(Context&);
CheckResult checkMoveOrdering(Context&);
CheckResult checkTreeShape(Context&);
CheckResult checkTimeSplit(Context&);
CheckResult checkDeterminism(Context&);
CheckResult checkIterations(Context&);

CheckResult checkTactics(Context&);
CheckResult checkMateScores(Context&);

} // !namespace flightschool

#endif
