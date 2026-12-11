#include <algorithm>
#include <cmath>
#include <optional>

#include "Evaluator.hpp"
#include "AttackDetector.hpp"
#include "AttackTables.hpp"
#include "LegalMoveGenerator.hpp"
#include "PseudoLegalMoveGenerator.hpp"

#include "Fen.hpp"
#include "Internal.hpp"

namespace flightschool {

namespace {
	//ordering, tree shape and time split look at one iteration, so positions that reach different depths stay comparable
	constexpr int REFERENCE_DEPTH = 5;
	const IterationRecord* referenceIteration(const SweepPosition& entry) {
		if (const IterationRecord* iteration = entry.run.completeAt(REFERENCE_DEPTH)) return iteration;
		return entry.run.deepestComplete();	//didn't get that far: the deepest one there is
	}

	const Tone POSITION_TONES[] = { Tone::BLUE, Tone::ORANGE, Tone::GREEN, Tone::GREY, Tone::LIGHT_BLUE, Tone::RED };
	Tone toneFor(std::size_t index) { return POSITION_TONES[index % std::size(POSITION_TONES)]; }

	std::string emptySweepSummary() { return "no benchmark position finished depth 1"; }

	bool hasPoints(const LineChart& chart) {
		return std::any_of(chart.series.begin(), chart.series.end(), [](const LineSeries& s) { return !s.points.empty(); });
	}

	std::string moveAndScore(Move move, EvalValue score) {
		return move ? fen::moveToUci(move) + " (" + formatFixed(score, 2) + ")" : "-";
	}
}

CheckResult checkSearchDepth(Context& context) {
	CheckResult result;
	const std::vector<SweepPosition>& sweep = context.sweep();
	const long long cap = context.options.searchTimeCapMs;

	ColumnChart timeChart{ "Time to depth", "log scale · one iterative deepening search per position, a column when an iteration is done · quiescence depth "
		+ std::to_string(context.options.quiescenceDepth), "Depth", "ms", true, {}, {} };
	int deepestShown = 0;
	LineChart nodeChart{ "Nodes per iteration", "log scale · each iteration alone · dashed = main search only", "Depth", "nodes", true, {} };
	Table table{ "How deep within " + formatTime(static_cast<double>(cap)), { "Position", "Depth", "Time to depth", "Nodes to depth", "Speed", "Best move", "Stopped because" }, {}, {} };
	BarChart fixedDepth{ "Time to depth 4", "log scale · iterations 1 to 4", true, true, {}, ValueKind::MILLISECONDS };
	BarChart speed{ "Search speed", "all nodes of the search (also the unfinished iteration) / its whole time", false, false, {}, ValueKind::PER_SECOND };

	int shallow = 0;
	double speedSum = 0;
	int speedCount = 0;
	for (std::size_t index = 0; index < sweep.size(); ++index) {
		const SweepPosition& entry = sweep[index];
		const SearchRun& run = entry.run;
		const std::string name(entry.position->name);
		ColumnSeries time{ name, {}, toneFor(index) };
		LineSeries nodes{ name, {}, toneFor(index), false };
		LineSeries mainNodes{ name + " (main)", {}, toneFor(index), true };
		std::uint64_t nodesSoFar = 0;
		std::uint64_t nodesToDeepest = 0;
		bool reached4 = false;
		for (const IterationRecord& iteration : run.iterations) {
			if (!iteration.completed) continue;
			nodesSoFar += iteration.stats.totalNodes();
			nodesToDeepest = nodesSoFar;
			if (time.values.size() < static_cast<std::size_t>(iteration.depth)) time.values.resize(static_cast<std::size_t>(iteration.depth), std::nan(""));
			time.values[static_cast<std::size_t>(iteration.depth) - 1] = std::max(iteration.endMs, 0.001);
			deepestShown = std::max(deepestShown, iteration.depth);
			nodes.points.push_back({ static_cast<double>(iteration.depth), std::max<double>(1, static_cast<double>(iteration.stats.totalNodes())) });
			mainNodes.points.push_back({ static_cast<double>(iteration.depth), std::max<double>(1, static_cast<double>(iteration.stats.mainNodes)) });
			const std::string id = "search." + slug(name) + ".d" + std::to_string(iteration.depth) + ".ms";
			result.metrics.push_back({ id, name + " time to depth " + std::to_string(iteration.depth), iteration.endMs, "ms", true });
			if (iteration.depth == 4) {
				reached4 = true;
				fixedDepth.rows.push_back({ name, formatCount(static_cast<double>(nodesSoFar)) + " nodes", iteration.endMs, formatTime(iteration.endMs), id, toneFor(index) });
			}
		}
		if (!reached4 && context.options.maxSearchDepth >= 4 && !run.iterations.empty() && run.timedOut)
			fixedDepth.rows.push_back({ name, "not reached", static_cast<double>(cap), "> " + formatTime(static_cast<double>(cap)), "", Tone::RED });
		timeChart.series.push_back(time);
		nodeChart.series.push_back(nodes);
		nodeChart.series.push_back(mainNodes);

		const IterationRecord* deepest = run.deepestComplete();
		const int depth = deepest ? deepest->depth : 0;
		if (depth < 4 && !(deepest && !run.timedOut)) ++shallow;	//a forced mate found early isn't shallow
		result.metrics.push_back({ "search." + slug(name) + ".maxdepth", name + " depth reached", static_cast<double>(depth), "plies", false });

		const double allNodes = static_cast<double>(run.totalStats().totalNodes());
		const double nps = run.ms > 0.5 ? allNodes / (run.ms / 1000) : 0;	//below half a millisecond the clock says little
		if (nps > 0) {
			const std::string id = "search." + slug(name) + ".nps";
			speed.rows.push_back({ name, formatCount(allNodes) + " nodes in " + formatTime(run.ms), nps, formatCount(nps) + " n/s", id, toneFor(index) });
			result.metrics.push_back({ id, name + " search speed", nps, "nodes/s", false });
			speedSum += nps;
			++speedCount;
		}
		table.rows.push_back({ name, std::to_string(depth),
			deepest ? formatTime(deepest->endMs) : "-",
			deepest ? formatCount(static_cast<double>(nodesToDeepest)) : "-",
			nps > 0 ? formatCount(nps) + " n/s" : "-",
			deepest ? moveAndScore(deepest->bestMove, deepest->score) : "-",
			entry.stopReason });
		table.rowStatus.push_back(depth >= 4 || (deepest && !run.timedOut) ? Status::PASS : Status::WARN);
	}
	if (speedCount) {
		const double average = speedSum / speedCount;
		result.metrics.push_back({ "search.nps", "Search speed, average", average, "nodes/s", false });
		result.blocks.push_back(Headline{ Status::INFO, "", { { "Search speed", average, formatCount(average) + " n/s", "search.nps", ValueKind::PER_SECOND, false },
			{ "", 0, "average of " + std::to_string(speedCount) + " positions, every node of every iteration counted", "", ValueKind::COUNT, true } } });
	}
	for (int depth = 1; depth <= deepestShown; ++depth) timeChart.categories.push_back(std::to_string(depth));
	if (!fixedDepth.rows.empty()) result.blocks.push_back(fixedDepth);
	if (deepestShown) result.blocks.push_back(timeChart);
	result.blocks.push_back(nodeChart);
	if (!speed.rows.empty()) result.blocks.push_back(speed);
	result.blocks.push_back(table);
	result.status = sweep.empty() ? Status::SKIPPED : (shallow ? Status::WARN : Status::PASS);
	result.summary = sweep.empty() ? emptySweepSummary()
		: (shallow ? std::to_string(shallow) + " of " + std::to_string(sweep.size()) + " positions don't reach depth 4 within the cap"
			: "every benchmark position reaches depth 4 or more within " + formatTime(static_cast<double>(cap)));
	return result;
}

CheckResult checkMoveOrdering(Context& context) {
	CheckResult result;
	const std::vector<SweepPosition>& sweep = context.sweep();
	const std::string where = "main search, iteration " + std::to_string(REFERENCE_DEPTH);
	BarChart firstMove{ "Cutoffs on the first move", where, false, false, {}, ValueKind::PERCENT };
	BarChart avgIndex{ "Moves tried until a cutoff", "average position of the cutoff move, iteration " + std::to_string(REFERENCE_DEPTH), false, true, {}, ValueKind::DECIMAL };
	StackChart spread{ "Which move caused the cutoff", where, {} };
	Table table{ "Details", { "Position", "Iteration", "Cutoffs", "1st move", "Avg. index", "Quiescence 1st move", "Best root move was tried as #" }, {}, {} };
	double weightedFirst = 0, cutoffSum = 0;
	for (const SweepPosition& entry : sweep) {
		const IterationRecord* iteration = referenceIteration(entry);
		if (!iteration || iteration->stats.mainCutoffs == 0) continue;
		const ProbeStats& s = iteration->stats;
		const std::string name(entry.position->name);
		const double first = static_cast<double>(s.mainFirstMoveCutoffs) / static_cast<double>(s.mainCutoffs);
		const double index = static_cast<double>(s.mainCutoffIndexSum) / static_cast<double>(s.mainCutoffs);
		const double qFirst = s.qCutoffs ? static_cast<double>(s.qFirstMoveCutoffs) / static_cast<double>(s.qCutoffs) : 0;
		weightedFirst += first * static_cast<double>(s.mainCutoffs);
		cutoffSum += static_cast<double>(s.mainCutoffs);

		const std::string depthText = "depth " + std::to_string(iteration->depth);
		firstMove.rows.push_back({ name, depthText, first * 100, formatPercent(first), "search.ordering." + slug(name) + ".first", Tone::BLUE });
		avgIndex.rows.push_back({ name, depthText, index, formatFixed(index, 2), "search.ordering." + slug(name) + ".index", Tone::LIGHT_BLUE });
		result.metrics.push_back({ "search.ordering." + slug(name) + ".first", name + " first-move cutoffs", first * 100, "%", false });
		result.metrics.push_back({ "search.ordering." + slug(name) + ".index", name + " avg. cutoff index", index, "", true });

		StackRow row{ name, iteration->depth == REFERENCE_DEPTH ? "" : depthText, formatCount(static_cast<double>(s.mainCutoffs)) + " cutoffs", {} };
		const char* labels[6] = { "1st", "2nd", "3rd", "4th", "5th", "6th+" };
		const Tone tones[6] = { Tone::BLUE, Tone::LIGHT_BLUE, Tone::GREY, Tone::LIGHT_GREY, Tone::ORANGE, Tone::RED };
		for (int i = 0; i < 6; ++i) row.segments.push_back({ labels[i], static_cast<double>(s.cutoffAtIndex[i]), tones[i] });
		spread.rows.push_back(row);

		table.rows.push_back({ name, std::to_string(iteration->depth), formatCount(static_cast<double>(s.mainCutoffs)), formatPercent(first), formatFixed(index, 2),
			s.qCutoffs ? formatPercent(qFirst) : "-", std::to_string(s.rootBestIndex) + " of " + std::to_string(s.rootMoves) });
		table.rowStatus.push_back(first >= 0.85 ? Status::PASS : (first >= 0.7 ? Status::INFO : Status::WARN));
	}
	if (cutoffSum == 0) {
		result.status = Status::SKIPPED;
		result.summary = sweep.empty() ? emptySweepSummary() : "no cutoffs recorded";
		return result;
	}
	const double overall = weightedFirst / cutoffSum;
	result.metrics.push_back({ "search.ordering.first", "First-move cutoffs, all positions", overall * 100, "%", false });
	result.blocks.push_back(firstMove);
	result.blocks.push_back(avgIndex);
	result.blocks.push_back(spread);
	result.blocks.push_back(Note{ "The root moves are tried in the order the previous iteration left them (its best move first), "
		"\"Best root move was tried as #\" shows how often that order held up." });
	result.blocks.push_back(table);
	result.quickBlocks.push_back(spread);
	result.status = overall >= 0.85 ? Status::PASS : (overall >= 0.7 ? Status::INFO : Status::WARN);
	result.summary = formatPercent(overall) + " of all main-search cutoffs happen on the first move";
	return result;
}

CheckResult checkTreeShape(Context& context) {
	CheckResult result;
	const std::vector<SweepPosition>& sweep = context.sweep();
	LineChart ebfChart{ "Effective branching factor", "nodes of iteration d / nodes of iteration d − 1", "Depth", "", false, {} };
	BarChart quiescenceShare{ "Quiescence share of the tree", "iteration " + std::to_string(REFERENCE_DEPTH), false, true, {}, ValueKind::PERCENT };
	Table table{ "Tree shape of iteration " + std::to_string(REFERENCE_DEPTH), { "Position", "Iteration", "EBF", "Children per node", "Q-children per node", "Quiescence", "Seldepth", "Evals per node" }, {}, {} };
	double ebfSum = 0;
	int ebfCount = 0;
	for (std::size_t index = 0; index < sweep.size(); ++index) {
		const SweepPosition& entry = sweep[index];
		const std::vector<IterationRecord>& iterations = entry.run.iterations;
		const std::string name(entry.position->name);
		LineSeries ebf{ name, {}, toneFor(index), false };
		double referenceEbf = 0;
		for (std::size_t i = 1; i < iterations.size(); ++i) {
			if (!iterations[i].completed || !iterations[i - 1].completed || iterations[i - 1].stats.totalNodes() == 0) continue;
			const double value = static_cast<double>(iterations[i].stats.totalNodes()) / static_cast<double>(iterations[i - 1].stats.totalNodes());
			ebf.points.push_back({ static_cast<double>(iterations[i].depth), value });
			if (iterations[i].depth == REFERENCE_DEPTH) referenceEbf = value;
		}
		ebfChart.series.push_back(ebf);
		if (referenceEbf > 0) {
			ebfSum += referenceEbf;
			++ebfCount;
			result.metrics.push_back({ "search.tree." + slug(name) + ".ebf", name + " effective branching factor", referenceEbf, "", true });
		}
		const IterationRecord* iteration = referenceIteration(entry);
		if (!iteration) continue;
		const ProbeStats& s = iteration->stats;
		const double total = std::max<double>(1, static_cast<double>(s.totalNodes()));
		const double qShare = static_cast<double>(s.quiescenceNodes) / total;
		const double children = s.mainInteriorNodes ? static_cast<double>(s.mainChildren) / static_cast<double>(s.mainInteriorNodes) : 0;
		const double qChildren = s.quietInteriorNodes ? static_cast<double>(s.quietChildren) / static_cast<double>(s.quietInteriorNodes) : 0;
		quiescenceShare.rows.push_back({ name, formatCount(static_cast<double>(s.quiescenceNodes)) + " of " + formatCount(total) + " nodes", qShare * 100, formatPercent(qShare), "search.tree." + slug(name) + ".qshare", Tone::GREY });
		result.metrics.push_back({ "search.tree." + slug(name) + ".qshare", name + " quiescence share", qShare * 100, "%", true });
		result.metrics.push_back({ "search.tree." + slug(name) + ".seldepth", name + " seldepth", static_cast<double>(s.selDepth), "plies", false });
		table.rows.push_back({ name, std::to_string(iteration->depth), referenceEbf > 0 ? formatFixed(referenceEbf, 1) : "-", formatFixed(children, 1), formatFixed(qChildren, 1),
			formatPercent(qShare, 0), std::to_string(s.selDepth), formatFixed(static_cast<double>(s.evaluations) / total, 2) });
		table.rowStatus.push_back(Status::INFO);
	}
	if (sweep.empty()) { result.status = Status::SKIPPED; result.summary = emptySweepSummary(); return result; }

	//the one number: branching factor from iteration 4 to 5, averaged over the positions that got there
	const std::string pair = "iteration " + std::to_string(REFERENCE_DEPTH - 1) + " → " + std::to_string(REFERENCE_DEPTH);
	if (ebfCount) {
		const double average = ebfSum / ebfCount;
		result.metrics.push_back({ "search.tree.ebf", "Effective branching factor, average", average, "", true });
		const Headline headline{ Status::INFO, "", { { "Effective branching factor", average, formatFixed(average, 2), "search.tree.ebf", ValueKind::DECIMAL, true },
			{ "", 0, pair + ", average of " + std::to_string(ebfCount) + " positions", "", ValueKind::COUNT, true } } };
		result.blocks.push_back(headline);
		result.quickBlocks.push_back(headline);
		result.summary = "effective branching factor " + formatFixed(average, 2) + " (" + pair + ", average)";
	} else {
		result.summary = "no position finished depth " + std::to_string(REFERENCE_DEPTH);
	}
	if (hasPoints(ebfChart)) {
		result.blocks.push_back(ebfChart);
		result.quickBlocks.push_back(ebfChart);
	}
	if (!quiescenceShare.rows.empty()) result.blocks.push_back(quiescenceShare);
	if (!table.rows.empty()) result.blocks.push_back(table);
	result.status = Status::INFO;
	return result;
}

namespace {
	//Searcher::orderMoves is private for now: once it is public (or Flight School is a friend), move ordering
	//gets its own segment in the time split without any change here. Detected at compile time
	template <typename S>
	concept CanOrderMoves = requires(S searcher, MoveList& list, const Position& pos) { searcher.orderMoves(list, pos); };

	template <typename S = Searcher>
	std::optional<double> orderingNs(const MoveList& list, const Position& pos) {
		if constexpr (CanOrderMoves<S>) {
			if (list.count == 0) return 0.0;
			S searcher;
			MoveList copy = list;
			const double withCopy = nanosecondsPerCall([&] { copy = list; searcher.orderMoves(copy, pos); sink(copy.moves[0]); }, 8);
			const double copyOnly = nanosecondsPerCall([&] { copy = list; sink(copy.moves[copy.count - 1]); }, 4);
			return std::max(0.0, withCopy - copyOnly);
		} else {
			(void)list; (void)pos;
			return std::nullopt;
		}
	}

	struct Segment { const char* id; const char* label; Tone tone; };
	//Rest holds move ordering as long as it can't be measured on its own (Searcher::orderMoves is private)
	constexpr const char* REST_WITH_ORDERING = "Move ordering + rest";
	//order = order in the bars
	constexpr Segment SEGMENTS[] = {
		{ "eval", "Evaluation", Tone::GREY },
		{ "ordering", "Move ordering", Tone::ORANGE },
		{ "pseudo", "Pseudo-legal generation", Tone::BLUE },
		{ "slider", "Slider attacks", Tone::RED },
		{ "checktest", "Check tests", Tone::GREEN },
		{ "make", "Make / unmake", Tone::LIGHT_BLUE },
		{ "draw", "Draw checks", Tone::DARK_GREEN },
		{ "probe", "Measuring (probe)", Tone::PURPLE },
		{ "rest", "Rest", Tone::LIGHT_GREY },
	};
	constexpr std::size_t SEGMENT_COUNT = std::size(SEGMENTS);
}

CheckResult checkTimeSplit(Context& context) {
	CheckResult result;
	const std::vector<SweepPosition>& sweep = context.sweep();
	StackChart chart{ "Per position", "modelled, iterations 1 to " + std::to_string(REFERENCE_DEPTH) + " (the time to that depth)", {} };
	Table table{ "Per position", { "Position", "Time to depth" }, {}, {} };
	for (const Segment& segment : SEGMENTS) table.header.push_back(segment.label);
	Evaluator evaluator;
	bool orderingMeasured = true;
	double shareSum[SEGMENT_COUNT] = {};
	int positions = 0;

	for (const SweepPosition& entry : sweep) {
		const IterationRecord* reference = referenceIteration(entry);
		if (!reference || reference->endMs < 1) continue;
		context.report(std::string(entry.position->name));
		BoardState board = boardFromFen(entry.position->fen);
		const Position pos = board.getPosition();
		//everything the search did until the reference iteration was done: that iteration and all before it
		ProbeStats s;
		s.fullGenerations = 0;
		for (const IterationRecord& iteration : entry.run.iterations)
			if (iteration.completed && iteration.depth <= reference->depth) s += iteration.stats;
		const Color us = pos.side_to_move;
		const Bitboard own = pos.color_occupancy[us], enemy = pos.color_occupancy[!us];

		//costs on this position (deeper nodes look a bit different, good enough for a split)
		const double evalNs = nanosecondsPerCall([&] { sink(static_cast<std::uint64_t>(evaluator.overallScore(pos) * 100)); }, 8);
		const double genNs = nanosecondsPerCall([&] { sink(getPseudoLegalMovesInPosition(pos).count); }, 8);
		const double captureNs = nanosecondsPerCall([&] { sink(getPseudoLegalCapturesInPosition(pos).count); }, 8);
		const double inCheckNs = nanosecondsPerCall([&] { sink(isInCheck(us, pos)); }, 4);
		const double rookNs = nanosecondsPerCall([&] { for (Square sq = 0; sq < 64; ++sq) sink(getRookAttacks(sq, own, enemy)); }, 4) / 64;
		const double bishopNs = nanosecondsPerCall([&] { for (Square sq = 0; sq < 64; ++sq) sink(getBishopAttacks(sq, own, enemy)); }, 4) / 64;
		const MoveList pseudo = getPseudoLegalMovesInPosition(pos);
		const MoveList captures = getPseudoLegalCapturesInPosition(pos);
		double makeNs = 0;
		if (pseudo.count) {
			makeNs = nanosecondsPerCall([&] {
				for (std::size_t i = 0; i < pseudo.count; ++i) { board.makeMove(pseudo.moves[i]); board.unmakeMove(); }
			}, 8) / static_cast<double>(pseudo.count);
		}
		LegalMoveGenerator generator;
		const MoveList legal = generator.generateLegalMovesInPosition(pos, board);
		//draw rules are checked at every node above the horizon; the repetition scan grows with the line, a few plies deep is typical
		BoardState drawBoard = board;
		for (std::size_t i = 0; i < std::min<std::size_t>(legal.count, 4) && i < 4; ++i) {
			const Position before = drawBoard.getPosition();
			const MoveList moves = generator.generateLegalMovesInPosition(before, drawBoard);
			if (!moves.count) break;
			drawBoard.makeMove(moves.moves[0]);
		}
		const double drawNs = nanosecondsPerCall([&] { sink(static_cast<std::uint64_t>(drawBoard.getDrawStatus().reason)); }, 4);
		//what the probe itself adds per node (enter + leave), so it isn't blamed on the engine
		const double probeNs = [&] {
			SearchProbe probe(nullptr, 64, nullptr);
			const SearchInfo info{ 3, 1, -1.0f, 1.0f, std::nullopt };
			return nanosecondsPerCall([&] { probe.enterNode(0, info); probe.leaveNode(0.0f); }, 4);
		}();
		const std::optional<double> orderFull = orderingNs(pseudo, pos);
		const std::optional<double> orderCaptures = orderingNs(captures, pos);
		if (!orderFull) orderingMeasured = false;

		//one slider lookup per bishop and rook, two per queen; every check test does one of each
		const double rooks = BB::popCount(pos.pieces[us][ROOK] | pos.pieces[us][QUEEN]);
		const double bishops = BB::popCount(pos.pieces[us][BISHOP] | pos.pieces[us][QUEEN]);
		const double sliderPerList = rooks * rookNs + bishops * bishopNs;
		const double fullLists = static_cast<double>(s.fullGenerations);
		const double captureLists = static_cast<double>(s.quietInteriorNodes);	//at least these generated captures
		//moves tried = legal moves entered + the illegal ones the observer never sees
		const double illegalFactor = legal.count ? std::clamp(static_cast<double>(pseudo.count) / static_cast<double>(legal.count), 1.0, 3.0) : 1.0;
		const double tried = static_cast<double>(s.totalNodes()) * illegalFactor;

		double ns[SEGMENT_COUNT] = {};
		ns[0] = static_cast<double>(s.evaluations) * evalNs;
		ns[1] = orderFull ? fullLists * *orderFull + captureLists * orderCaptures.value_or(0) : 0;
		ns[2] = fullLists * std::max(0.0, genNs - sliderPerList) + captureLists * std::max(0.0, captureNs - sliderPerList);
		ns[3] = (fullLists + captureLists) * sliderPerList + tried * (rookNs + bishopNs);
		ns[4] = tried * std::max(0.0, inCheckNs - rookNs - bishopNs);
		ns[5] = tried * makeNs;
		ns[6] = fullLists * drawNs;
		ns[7] = static_cast<double>(s.totalNodes()) * probeNs;
		const double measured = reference->endMs * 1e6;
		double modelled = 0;
		for (std::size_t i = 0; i + 1 < SEGMENT_COUNT; ++i) modelled += ns[i];
		ns[SEGMENT_COUNT - 1] = std::max(0.0, measured - modelled);
		const double whole = std::max(measured, modelled);	//the model can overshoot a little, never show more than 100%

		StackRow row{ std::string(entry.position->name), "depth " + std::to_string(reference->depth), formatTime(reference->endMs), {} };
		std::vector<std::string> cells = { std::string(entry.position->name), formatTime(reference->endMs) };
		for (std::size_t i = 0; i < SEGMENT_COUNT; ++i) {
			const double share = ns[i] / whole;
			shareSum[i] += share;
			if (i == 1 && !orderFull) { cells.push_back("-"); continue; }
			const char* label = (i == SEGMENT_COUNT - 1 && !orderFull) ? REST_WITH_ORDERING : SEGMENTS[i].label;
			row.segments.push_back({ label, ns[i], SEGMENTS[i].tone });
			cells.push_back(formatPercent(share, 0));
			result.metrics.push_back({ "search.split." + slug(entry.position->name) + "." + SEGMENTS[i].id, std::string(entry.position->name) + " " + SEGMENTS[i].label + " share", share * 100, "%", true });
		}
		chart.rows.push_back(row);
		table.rows.push_back(cells);
		table.rowStatus.push_back(Status::INFO);
		++positions;
	}
	if (!positions) { result.status = Status::SKIPPED; result.summary = emptySweepSummary(); return result; }

	//one line: the average share of every stage
	Headline averages{ Status::INFO, "Average:", {} };
	std::string summary;
	for (std::size_t i = 0; i < SEGMENT_COUNT; ++i) {
		if (i == 1 && !orderingMeasured) continue;
		const double share = shareSum[i] / positions;
		const std::string id = std::string("search.split.avg.") + SEGMENTS[i].id;
		const std::string label = (i == SEGMENT_COUNT - 1 && !orderingMeasured) ? REST_WITH_ORDERING : SEGMENTS[i].label;
		averages.figures.push_back({ label, share * 100, formatPercent(share, 0), id, ValueKind::PERCENT, true });
		result.metrics.push_back({ id, std::string("Average ") + SEGMENTS[i].label + " share", share * 100, "%", true });
		summary += (summary.empty() ? "" : ", ") + formatPercent(share, 0) + " " + label;
	}
	if (!orderingMeasured) {	//no empty column
		table.header.back() = REST_WITH_ORDERING;
		table.header.erase(table.header.begin() + 3);
		for (std::vector<std::string>& cells : table.rows) cells.erase(cells.begin() + 3);
	}
	table.title = "Share of measured time";
	result.blocks.push_back(averages);
	result.blocks.push_back(chart);
	result.blocks.push_back(table);
	result.quickBlocks.push_back(averages);
	result.quickBlocks.push_back(chart);
	result.status = Status::INFO;
	result.summary = summary;
	return result;
}

CheckResult checkDeterminism(Context& context) {
	CheckResult result;
	Table table{ "Same search twice", { "Position", "Depth", "Best move", "Score", "Nodes (all iterations)", "Same?" }, {}, {} };
	int differences = 0;
	for (const char* name : { "Start position", "Kiwipete", "Sicilian English Attack" }) {
		const auto& library = getTestPositions();
		const auto it = std::find_if(library.begin(), library.end(), [&](const TestPosition& p) { return p.name == name; });
		if (it == library.end() || context.cancelled()) continue;
		context.report(name);
		const BoardState board = boardFromFen(it->fen);
		const SearchRun a = runSearch(board, 4, context.options.quiescenceDepth, context.options.searchTimeCapMs, context.options.cancel);
		const SearchRun b = runSearch(board, 4, context.options.quiescenceDepth, context.options.searchTimeCapMs, context.options.cancel);
		if (!a.completed || !b.completed) {
			table.rows.push_back({ name, "4", "-", "-", "-", "didn't finish" });
			table.rowStatus.push_back(Status::SKIPPED);
			continue;
		}
		//every iteration has to match, not only the last: the next one builds on what the one before left behind
		const std::uint64_t nodesA = a.totalStats().totalNodes(), nodesB = b.totalStats().totalNodes();
		bool iterationsSame = a.iterations.size() == b.iterations.size();
		for (std::size_t i = 0; iterationsSame && i < a.iterations.size(); ++i)
			iterationsSame = a.iterations[i].bestMove == b.iterations[i].bestMove && a.iterations[i].score == b.iterations[i].score
				&& a.iterations[i].stats.totalNodes() == b.iterations[i].stats.totalNodes();
		const bool same = a.bestMove == b.bestMove && a.score == b.score && nodesA == nodesB && iterationsSame;
		if (!same) ++differences;
		table.rows.push_back({ name, "4", fen::moveToUci(a.bestMove) + (a.bestMove == b.bestMove ? "" : " / " + fen::moveToUci(b.bestMove)),
			formatFixed(a.score, 2) + (a.score == b.score ? "" : " / " + formatFixed(b.score, 2)),
			formatCount(static_cast<double>(nodesA)) + (nodesA == nodesB ? "" : " / " + formatCount(static_cast<double>(nodesB))),
			same ? "yes" : (iterationsSame ? "no" : "no (iterations differ)") });
		table.rowStatus.push_back(same ? Status::PASS : Status::FAIL);
	}
	result.blocks.push_back(table);
	result.status = differences ? Status::FAIL : Status::PASS;
	result.summary = differences ? std::to_string(differences) + " searches gave different results the second time" : "repeated searches are identical";
	return result;
}

//what the iterative deepening itself costs and brings: the time the earlier iterations take, the time lost to the
//iteration the cap cuts off, and how the best move develops from one depth to the next
CheckResult checkIterations(Context& context) {
	CheckResult result;
	const std::vector<SweepPosition>& sweep = context.sweep();
	StackChart timeline{ "Where the thinking time went", "one iterative deepening search per position, up to the depth limit or the cap", {} };
	Table moves{ "Best move per iteration", { "Position", "Best move (score) by depth", "Changes", "Settled at" }, {}, {} };
	Table detail{ "Iterations in detail", { "Position", "Depth", "Time", "Time to depth", "Nodes", "EBF", "Best move", "Root moves" }, {}, {} };

	double earlierSum = 0, changesSum = 0, settledSum = 0, unfinishedSum = 0;
	int positions = 0, timedOut = 0;
	for (const SweepPosition& entry : sweep) {
		const SearchRun& run = entry.run;
		const IterationRecord* deepest = run.deepestComplete();
		if (!deepest) continue;
		const std::string name(entry.position->name);

		//the best move, depth by depth
		std::vector<const IterationRecord*> complete;
		for (const IterationRecord& iteration : run.iterations)
			if (iteration.completed) complete.push_back(&iteration);
		int changes = 0;
		std::string line;
		for (std::size_t i = 0; i < complete.size(); ++i) {
			const bool changed = i > 0 && complete[i]->bestMove != complete[i - 1]->bestMove;
			changes += changed;
			line += (line.empty() ? "" : " · ") + std::string("d") + std::to_string(complete[i]->depth) + " "
				+ (changed || i == 0 ? moveAndScore(complete[i]->bestMove, complete[i]->score) : "= (" + formatFixed(complete[i]->score, 2) + ")");
		}
		int settledAt = deepest->depth;
		for (auto it = complete.rbegin(); it != complete.rend() && (*it)->bestMove == deepest->bestMove; ++it) settledAt = (*it)->depth;
		if (const IterationRecord* cut = run.unfinished())
			line += " · d" + std::to_string(cut->depth) + " unfinished (" + std::to_string(cut->stats.rootMoves) + " of " + std::to_string(deepest->stats.rootMoves) + " root moves)";

		//the thinking time in four parts: earlier iterations, the one before the deepest, the deepest, the unfinished one
		const IterationRecord* previous = complete.size() >= 2 ? complete[complete.size() - 2] : nullptr;
		const double earlierMs = previous ? previous->startMs : 0;
		const double previousMs = previous ? deepest->startMs - previous->startMs : deepest->startMs;
		const double deepestMs = deepest->ms();
		const double unfinishedMs = run.timedOut ? std::max(0.0, run.ms - deepest->endMs) : 0;
		StackRow row{ name, "depth " + std::to_string(deepest->depth) + " · best move settled at depth " + std::to_string(settledAt)
			+ (changes ? ", " + std::to_string(changes) + (changes == 1 ? " change" : " changes") : ", never changed"), formatTime(run.ms), {} };
		row.segments.push_back({ "Earlier iterations", earlierMs, Tone::LIGHT_GREY });
		row.segments.push_back({ "Iteration before the deepest", previousMs, Tone::LIGHT_BLUE });
		row.segments.push_back({ "Deepest complete iteration", deepestMs, Tone::BLUE });
		row.segments.push_back({ "Unfinished iteration (cut off)", unfinishedMs, Tone::ORANGE });
		timeline.rows.push_back(row);

		moves.rows.push_back({ name, line, std::to_string(changes), "depth " + std::to_string(settledAt) });
		moves.rowStatus.push_back(Status::INFO);

		std::uint64_t previousNodes = 0;
		for (const IterationRecord& iteration : run.iterations) {
			const std::uint64_t nodes = iteration.stats.totalNodes();
			detail.rows.push_back({ name, std::to_string(iteration.depth) + (iteration.completed ? "" : " (cut off)"), formatTime(iteration.ms()),
				iteration.completed ? formatTime(iteration.endMs) : "-", formatCount(static_cast<double>(nodes)),
				iteration.completed && previousNodes ? formatFixed(static_cast<double>(nodes) / static_cast<double>(previousNodes), 1) : "-",
				moveAndScore(iteration.bestMove, iteration.score),
				std::to_string(iteration.stats.rootMoves) + (iteration.completed ? "" : " of " + std::to_string(deepest->stats.rootMoves)) });
			detail.rowStatus.push_back(iteration.completed ? Status::INFO : Status::WARN);
			previousNodes = iteration.completed ? nodes : 0;
		}

		//only positions that got through two iterations say anything about the deepening
		if (complete.size() < 2) continue;
		const double earlierShare = deepest->startMs / std::max(deepest->endMs, 1e-6);
		earlierSum += earlierShare;
		changesSum += changes;
		settledSum += settledAt;
		++positions;
		result.metrics.push_back({ "search.iter." + slug(name) + ".earlier", name + " share of earlier iterations in the time to depth", earlierShare * 100, "%", true });
		result.metrics.push_back({ "search.iter." + slug(name) + ".changes", name + " best move changes", static_cast<double>(changes), "", true });
		result.metrics.push_back({ "search.iter." + slug(name) + ".settled", name + " best move settled at depth", static_cast<double>(settledAt), "plies", true });
		if (run.timedOut && run.ms > 0) {
			const double share = unfinishedMs / run.ms;
			unfinishedSum += share;
			++timedOut;
			result.metrics.push_back({ "search.iter." + slug(name) + ".unfinished", name + " share of the unfinished iteration", share * 100, "%", true });
		}
	}
	if (!positions) {	//no data, no blocks: the quick report then leaves the section out
		result.status = Status::SKIPPED;
		result.summary = sweep.empty() ? emptySweepSummary() : "no benchmark position got through two iterations";
		return result;
	}

	const double earlier = earlierSum / positions;
	Headline headline{ Status::INFO, "", {} };
	headline.figures.push_back({ "Earlier iterations", earlier * 100, formatPercent(earlier, 0) + " of the time to depth", "search.iter.earlier", ValueKind::PERCENT, true });
	result.metrics.push_back({ "search.iter.earlier", "Share of earlier iterations in the time to depth, average", earlier * 100, "%", true });
	if (timedOut) {
		const double unfinished = unfinishedSum / timedOut;
		headline.figures.push_back({ "Cut-off iteration", unfinished * 100, formatPercent(unfinished, 0) + " of the thinking time", "search.iter.unfinished", ValueKind::PERCENT, true });
		result.metrics.push_back({ "search.iter.unfinished", "Share of the unfinished iteration in the thinking time, average", unfinished * 100, "%", true });
	}
	headline.figures.push_back({ "Best move changes", changesSum / positions, formatFixed(changesSum / positions, 1) + " per search", "search.iter.changes", ValueKind::DECIMAL, true });
	result.metrics.push_back({ "search.iter.changes", "Best move changes per search, average", changesSum / positions, "", true });
	headline.figures.push_back({ "Settled at", settledSum / positions, "depth " + formatFixed(settledSum / positions, 1), "search.iter.settled", ValueKind::DECIMAL, true });
	result.metrics.push_back({ "search.iter.settled", "Depth the best move settled at, average", settledSum / positions, "plies", true });

	result.blocks.push_back(headline);
	result.blocks.push_back(timeline);
	result.blocks.push_back(Note{ "\"Earlier iterations\": time spent before the deepest complete iteration started, as a share of the time to that depth. "
		"The cut-off iteration is the one the cap stopped; the engine may still play its best move so far." });
	result.blocks.push_back(moves);
	result.blocks.push_back(detail);
	//the quick report gets the time to depth as columns too, the deepening at a glance
	ColumnChart columns{ "Time to depth", "log scale · a column per completed iteration", "Depth", "ms", true, {}, {} };
	int deepestShown = 0;
	for (std::size_t index = 0; index < sweep.size(); ++index) {
		ColumnSeries series{ std::string(sweep[index].position->name), {}, toneFor(index) };
		for (const IterationRecord& iteration : sweep[index].run.iterations) {
			if (!iteration.completed) continue;
			if (series.values.size() < static_cast<std::size_t>(iteration.depth)) series.values.resize(static_cast<std::size_t>(iteration.depth), std::nan(""));
			series.values[static_cast<std::size_t>(iteration.depth) - 1] = std::max(iteration.endMs, 0.001);
			deepestShown = std::max(deepestShown, iteration.depth);
		}
		columns.series.push_back(series);
	}
	for (int depth = 1; depth <= deepestShown; ++depth) columns.categories.push_back(std::to_string(depth));
	result.quickBlocks.push_back(headline);
	result.quickBlocks.push_back(columns);
	result.quickBlocks.push_back(timeline);
	result.status = Status::INFO;
	result.summary = "earlier iterations take " + formatPercent(earlier, 0) + " of the time to depth"
		+ (timedOut ? ", the cut-off one " + formatPercent(unfinishedSum / timedOut, 0) + " of the thinking time" : "")
		+ "; the best move settles at depth " + formatFixed(settledSum / positions, 1) + " on average";
	return result;
}

} // !namespace flightschool
