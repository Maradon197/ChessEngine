#include "Internal.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <stdexcept>

#include "Evaluator.hpp"
#include "Fen.hpp"
#include "LegalMoveGenerator.hpp"

namespace flightschool {

//---------------------------------------------------------------- formatting

std::string formatFixed(double value, int decimals) {
	char buffer[64];
	std::snprintf(buffer, sizeof buffer, "%.*f", decimals, value);
	return buffer;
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

SearchProbe::SearchProbe(int rootDepth, Clock::time_point deadline, std::atomic<bool>* cancel)
	: deadline(deadline), cancel(cancel) {
	frames.reserve(256);
	frames.push_back({ rootDepth, 0, 0 });
}

void SearchProbe::enterNode(Move, const SearchInfo& child) {
	if (--untilClockCheck == 0) {	//the clock is expensive compared to a node, look every few thousand
		untilClockCheck = 2048;
		if (Clock::now() > deadline || (cancel && cancel->load())) throw SearchAborted{};
	}
	++frames.back().children;
	if (child.remainingDepth >= 0) ++stats.mainNodes;
	else ++stats.quiescenceNodes;
	if (child.remainingDepth <= 0) ++stats.evaluations;
	else ++stats.fullGenerations;
	stats.selDepth = std::max(stats.selDepth, child.currentDepth);
	frames.push_back({ child.remainingDepth, 0, child.minGuaranteedScore });
}

void SearchProbe::leaveNode(EvalValue score) {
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
		if (score > rootBest) { rootBest = score; stats.rootBestIndex = static_cast<int>(parent.children); }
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

SearchRun runSearch(const BoardState& board, int depth, int quiescenceDepth, long long capMs, std::atomic<bool>* cancel) {
	SearchRun run;
	run.depth = depth;
	BoardState copy = board;
	LegalMoveGenerator generator;
	Evaluator evaluator;
	auto searcher = std::make_unique<Searcher>();
	searcher->setMaxQuiescenceDepth(quiescenceDepth);
	const Clock::time_point start = Clock::now();
	SearchProbe probe(depth, start + std::chrono::milliseconds(capMs), cancel);
	searcher->setObserver(&probe);
	try {
		const SearchResult result = searcher->searchPosition(copy, generator, evaluator, depth, SearchLimits::NO_SEARCH_TIME_LIMIT);
		run.completed = true;
		run.bestMove = result.bestMove;
		run.score = result.evaluation;
	} catch (const SearchAborted&) {
		run.cancelled = cancel && cancel->load();
	}
	run.ms = millisecondsSince(start);
	run.stats = probe.getStats();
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
		const BoardState board = boardFromFen(position.fen);
		for (int depth = 1; depth <= options.maxSearchDepth; ++depth) {
			if (cancelled()) { entry.stopReason = "cancelled"; break; }
			report(std::string(position.name) + ", depth " + std::to_string(depth));
			SearchRun run = runSearch(board, depth, options.quiescenceDepth, options.searchTimeCapMs, options.cancel);
			entry.runs.push_back(run);
			if (!run.completed) {
				entry.stopReason = run.cancelled ? "cancelled" : "depth " + std::to_string(depth) + " hit the " + formatTime(static_cast<double>(options.searchTimeCapMs)) + " cap";
				break;
			}
			//would the next depth blow the cap anyway? Then don't wait for it
			if (entry.runs.size() >= 2 && depth < options.maxSearchDepth) {
				const SearchRun& previous = entry.runs[entry.runs.size() - 2];
				const double growth = std::clamp(run.ms / std::max(previous.ms, 0.01), 2.0, 40.0);
				if (run.ms * growth > 2.0 * static_cast<double>(options.searchTimeCapMs)) {
					entry.stopReason = "depth " + std::to_string(depth + 1) + " predicted at ~" + formatTime(run.ms * growth);
					break;
				}
			}
		}
		if (entry.stopReason.empty()) entry.stopReason = "reached the depth limit " + std::to_string(options.maxSearchDepth);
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
		total += nanosecondsPerCall([&] { benchmarkSink += static_cast<std::uint64_t>(evaluator.overallScore(pos) * 100); }, 15);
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
