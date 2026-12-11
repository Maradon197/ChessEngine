#include "Internal.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <charconv>

#include "Evaluator.hpp"
#include "Fen.hpp"
#include "LegalMoveGenerator.hpp"

namespace flightschool {

//---------------------------------------------------------------- formatting

std::string formatFixed(double value, int decimals) {
	char buffer[64];
	auto [end, ec] = std::to_chars(buffer, buffer + sizeof buffer, value, std::chars_format::fixed, decimals);
	return std::string(buffer, ec == std::errc{} ? end : buffer);
}

std::string formatCount(double value) {
	const double magnitude = std::abs(value);
	if (magnitude >= 1e9) return formatFixed(value / 1e9, 2) + "G";
	if (magnitude >= 1e6) return formatFixed(value / 1e6, 2) + "M";
	if (magnitude >= 1e4) return formatFixed(value / 1e3, 1) + "k";
	if (magnitude >= 100 || value == std::floor(value)) return formatFixed(value, 0);
	return formatFixed(value, 2);
}

std::string formatTime(double ms) {
	if (ms < 1) return formatFixed(ms * 1000, ms < 0.01 ? 1 : 0) + " µs";
	if (ms < 1000) return formatFixed(ms, ms < 10 ? 2 : (ms < 100 ? 1 : 0)) + " ms";
	return formatFixed(ms / 1000, 2) + " s";
}

std::string formatNs(double ns) {
	if (ns < 1000) return formatFixed(ns, ns < 10 ? 1 : 0) + " ns";
	if (ns < 1e6) return formatFixed(ns / 1000, ns < 1e4 ? 2 : 1) + " µs";
	return formatFixed(ns / 1e6, 2) + " ms";
}

std::string formatPercent(double fraction, int decimals) {
	return formatFixed(fraction * 100, decimals) + "%";
}

std::string slug(std::string_view text) {
	std::string out;
	for (char c : text) {
		if (std::isalnum(static_cast<unsigned char>(c))) out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		else if (!out.empty() && out.back() != '-') out += '-';
	}
	while (!out.empty() && out.back() == '-') out.pop_back();
	return out;
}

//---------------------------------------------------------------- timing

double millisecondsSince(Clock::time_point start) {
	return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

double nanosecondsPerCall(const std::function<void()>& body, double minMs) {
	body();	//warm up caches
	std::uint64_t calls = 0;
	std::uint64_t batch = 1;
	const Clock::time_point start = Clock::now();
	double elapsed = 0;
	while (elapsed < minMs) {
		for (std::uint64_t i = 0; i < batch; ++i) body();
		calls += batch;
		batch *= 2;
		elapsed = millisecondsSince(start);
	}
	return elapsed * 1e6 / static_cast<double>(calls);
}

//---------------------------------------------------------------- boards

BoardState boardFromFen(std::string_view text) {
	const std::optional<Position> position = fen::parse(std::string(text));
	if (!position) throw std::runtime_error("broken FEN: " + std::string(text));
	BoardState board;
	board.setPosition(*position);
	return board;
}

std::uint64_t perft(BoardState& board, int depth) {
	LegalMoveGenerator generator;
	const Position position = board.getPosition();	//copy: the generator makes and unmakes moves on board
	const MoveList moves = generator.generateLegalMovesInPosition(position, board);
	if (depth <= 1) return depth == 1 ? moves.count : 1;	//bulk counting at the last ply
	std::uint64_t nodes = 0;
	for (std::size_t i = 0; i < moves.count; ++i) {
		board.makeMove(moves.moves[i]);
		nodes += perft(board, depth - 1);
		board.unmakeMove();
	}
	return nodes;
}

std::optional<Move> findLegalMove(BoardState& board, std::string_view uci) {
	LegalMoveGenerator generator;
	const Position position = board.getPosition();
	const MoveList moves = generator.generateLegalMovesInPosition(position, board);
	for (std::size_t i = 0; i < moves.count; ++i)
		if (fen::moveToUci(moves.moves[i]) == uci) return moves.moves[i];
	return std::nullopt;
}

//---------------------------------------------------------------- search probe

ProbeStats& ProbeStats::operator+=(const ProbeStats& other) {
	mainNodes += other.mainNodes;
	quiescenceNodes += other.quiescenceNodes;
	evaluations += other.evaluations;
	fullGenerations += other.fullGenerations;
	mainInteriorNodes += other.mainInteriorNodes; mainChildren += other.mainChildren;
	quietInteriorNodes += other.quietInteriorNodes; quietChildren += other.quietChildren;
	mainCutoffs += other.mainCutoffs; mainFirstMoveCutoffs += other.mainFirstMoveCutoffs; mainCutoffIndexSum += other.mainCutoffIndexSum;
	qCutoffs += other.qCutoffs; qFirstMoveCutoffs += other.qFirstMoveCutoffs;
	for (std::size_t i = 0; i < std::size(cutoffAtIndex); ++i) cutoffAtIndex[i] += other.cutoffAtIndex[i];
	selDepth = std::max(selDepth, other.selDepth);
	rootMoves = other.rootMoves;
	rootBestIndex = other.rootBestIndex;
	return *this;
}

SearchProbe::SearchProbe(Searcher* searcher, int maxDepth, std::atomic<bool>* cancel, std::function<bool(const IterationRecord&)> keepGoing)
	: searcher(searcher), maxDepth(maxDepth), cancel(cancel), keepGoing(std::move(keepGoing)), start(Clock::now()) {
	frames.reserve(256);
	frames.push_back({ maxDepth, 0, 0, 0 });	//counting without beginIteration (timing the probe itself) works too
}

double SearchProbe::now() const {
	return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

void SearchProbe::closeIteration(bool completed) {
	if (!running) return;
	current.completed = completed;
	current.endMs = now();
	iterations.push_back(current);
	running = false;
}

void SearchProbe::beginIteration(int depth) {
	if (ignoring) return;
	if (running) {
		closeIteration(true);	//the next one only begins when the one before got through
		const IterationRecord& done = iterations.back();
		if (depth > maxDepth || (keepGoing && !keepGoing(done))) {
			depthLimitHit = true;
			ignoring = true;
			if (searcher) searcher->setStopSearchFlag();	//the new iteration ends at its first node
			return;
		}
	}
	current = IterationRecord{};
	current.depth = depth;
	current.startMs = now();
	running = true;
	rootBest = -1e9f;
	frames.clear();
	frames.push_back({ depth, 0, 0, 0 });
}

void SearchProbe::finish(bool stopped) {
	if (ignoring) return;
	closeIteration(!stopped);	//not stopped: the last iteration ran through (the depth limit or a forced mate)
}

void SearchProbe::enterNode(Move move, const SearchInfo& child) {
	if (ignoring) return;
	if (--untilCancelCheck == 0) {	//an atomic load is cheap, but not free: every few thousand nodes is enough
		untilCancelCheck = 2048;
		if (cancel && cancel->load(std::memory_order_relaxed) && searcher) searcher->setStopSearchFlag();
	}
	ProbeStats& stats = current.stats;
	++frames.back().children;
	if (child.remainingDepth >= 0) ++stats.mainNodes;
	else ++stats.quiescenceNodes;
	if (child.remainingDepth <= 0) ++stats.evaluations;
	else ++stats.fullGenerations;
	stats.selDepth = std::max(stats.selDepth, child.currentDepth);
	frames.push_back({ child.remainingDepth, 0, child.minGuaranteedScore, move });
}

void SearchProbe::leaveNode(EvalValue score) {
	if (ignoring) return;
	ProbeStats& stats = current.stats;
	const Frame child = frames.back();
	frames.pop_back();
	Frame& parent = frames.back();

	//the child is done: was it an interior node?
	if (child.children > 0) {
		if (child.remaining > 0) { ++stats.mainInteriorNodes; stats.mainChildren += child.children; }
		else { ++stats.quietInteriorNodes; stats.quietChildren += child.children; }
	}

	if (frames.size() == 1) {	//a root move: the root never cuts off, but remember where its best move was
		++stats.rootMoves;
		if (score > rootBest) {
			rootBest = score;
			stats.rootBestIndex = static_cast<int>(parent.children);
			current.bestMove = child.move;
			current.score = score;
		}
		return;
	}

	//score is already in the parent's view (the searcher negates before calling leaveNode);
	//the parent cuts off when it reaches its beta, and child alpha = -parent beta
	if (score >= -child.childAlpha) {
		if (parent.remaining > 0) {
			++stats.mainCutoffs;
			stats.mainCutoffIndexSum += parent.children;
			if (parent.children == 1) ++stats.mainFirstMoveCutoffs;
			++stats.cutoffAtIndex[std::min<std::uint64_t>(parent.children, 6) - 1];
		} else {
			++stats.qCutoffs;
			if (parent.children == 1) ++stats.qFirstMoveCutoffs;
		}
	}
}

const IterationRecord* SearchRun::deepestComplete() const {
	for (auto it = iterations.rbegin(); it != iterations.rend(); ++it)
		if (it->completed) return &*it;
	return nullptr;
}

const IterationRecord* SearchRun::completeAt(int depth) const {
	for (const IterationRecord& iteration : iterations)
		if (iteration.completed && iteration.depth == depth) return &iteration;
	return nullptr;
}

const IterationRecord* SearchRun::unfinished() const {
	return !iterations.empty() && !iterations.back().completed ? &iterations.back() : nullptr;
}

ProbeStats SearchRun::totalStats() const {
	ProbeStats total;
	total.fullGenerations = 0;
	for (const IterationRecord& iteration : iterations) total += iteration.stats;
	return total;
}

SearchRun runSearch(const BoardState& board, int maxDepth, int quiescenceDepth, long long capMs, std::atomic<bool>* cancel,
	std::function<bool(const IterationRecord&)> keepGoing) {
	SearchRun run;
	run.maxDepth = maxDepth;
	BoardState copy = board;
	LegalMoveGenerator generator;
	Evaluator evaluator;
	auto searcher = std::make_unique<Searcher>();
	searcher->setMaxQuiescenceDepth(quiescenceDepth);
	if (cancel && cancel->load()) searcher->setStopSearchFlag();
	SearchProbe probe(searcher.get(), maxDepth, cancel, std::move(keepGoing));
	searcher->setObserver(&probe);
	const Clock::time_point start = Clock::now();
	//open-ended, so every iteration is reported; the probe ends it after maxDepth, the engine itself after capMs
	const SearchResult result = searcher->searchPosition(copy, generator, evaluator, SearchLimits::ITERATIVE_DEEPENING,
		std::max<long long>(capMs, 1));
	run.ms = millisecondsSince(start);
	const bool stopped = searcher->wasStopped();
	probe.finish(stopped);
	run.iterations = probe.getIterations();
	run.cancelled = stopped && !probe.stoppedByProbe() && cancel && cancel->load();
	run.timedOut = stopped && !probe.stoppedByProbe() && !run.cancelled;
	run.completed = !stopped || probe.stoppedByProbe();
	run.bestMove = result.bestMove;
	run.score = result.evaluation;
	return run;
}

//---------------------------------------------------------------- context

Context::Context(const Options& options, int checkCount) : options(options), checkCount(std::max(checkCount, 1)) {}

void Context::beginCheck(int index, const std::string& title) {
	checkIndex = index;
	checkTitle = title;
	report("");
}

void Context::report(const std::string& message) {
	if (!options.progress) return;
	options.progress(message.empty() ? checkTitle : checkTitle + ": " + message,
		static_cast<double>(checkIndex) / checkCount);
}

const std::vector<SweepPosition>& Context::sweep() {
	if (sweepCache) return *sweepCache;
	sweepCache.emplace();
	for (const TestPosition& position : getTestPositions()) {
		if (!position.searchBenchmark) continue;
		SweepPosition entry;
		entry.position = &position;
		if (cancelled()) { entry.stopReason = "cancelled"; sweepCache->push_back(std::move(entry)); continue; }
		report(std::string(position.name));
		const BoardState board = boardFromFen(position.fen);
		entry.run = runSearch(board, options.maxSearchDepth, options.quiescenceDepth, options.searchTimeCapMs, options.cancel,
			[&](const IterationRecord& done) { report(std::string(position.name) + ", depth " + std::to_string(done.depth + 1)); return true; });
		const SearchRun& run = entry.run;
		if (run.cancelled) entry.stopReason = "cancelled";
		else if (const IterationRecord* cut = run.unfinished())
			entry.stopReason = "depth " + std::to_string(cut->depth) + " unfinished at the " + formatTime(static_cast<double>(options.searchTimeCapMs)) + " cap";
		else if (run.depth() >= options.maxSearchDepth) entry.stopReason = "reached the depth limit " + std::to_string(options.maxSearchDepth);
		else if (run.timedOut) entry.stopReason = "hit the cap";
		else entry.stopReason = "forced mate found at depth " + std::to_string(run.depth());
		sweepCache->push_back(std::move(entry));
	}
	return *sweepCache;
}

double Context::evalNanoseconds() {
	if (evalNsCache) return *evalNsCache;
	Evaluator evaluator;
	double total = 0;
	int count = 0;
	for (const TestPosition& position : getTestPositions()) {
		const Position pos = boardFromFen(position.fen).getPosition();
		total += nanosecondsPerCall([&] { sink(static_cast<std::uint64_t>(evaluator.overallScore(pos) * 100)); }, 15);
		++count;
	}
	evalNsCache = total / count;
	return *evalNsCache;
}

std::string statusName(Status status) {
	switch (status) {
	case Status::PASS: return "PASS";
	case Status::WARN: return "WARN";
	case Status::FAIL: return "FAIL";
	case Status::INFO: return "INFO";
	case Status::SKIPPED: return "SKIPPED";
	}
	return "?";
}

} // !namespace flightschool
