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
	const SearchRun* deepestCompleted(const SweepPosition& entry) {
		for (auto it = entry.runs.rbegin(); it != entry.runs.rend(); ++it)
			if (it->completed) return &*it;
		return nullptr;
	}

	//ordering, tree shape and time split are compared at one fixed depth, so runs that reach different depths stay comparable
	constexpr int REFERENCE_DEPTH = 5;
	const SearchRun* referenceRun(const SweepPosition& entry) {
		for (const SearchRun& run : entry.runs)
			if (run.completed && run.depth == REFERENCE_DEPTH) return &run;
		return deepestCompleted(entry);	//didn't get that far: the deepest one there is
	}

	const Tone POSITION_TONES[] = { Tone::BLUE, Tone::ORANGE, Tone::GREEN, Tone::GREY, Tone::LIGHT_BLUE, Tone::RED };
	Tone toneFor(std::size_t index) { return POSITION_TONES[index % std::size(POSITION_TONES)]; }

	std::string emptySweepSummary() { return "no benchmark position finished depth 1"; }
}

CheckResult checkSearchDepth(Context& context) {
	CheckResult result;
	const std::vector<SweepPosition>& sweep = context.sweep();
	const long long cap = context.options.searchTimeCapMs;

	LineChart timeChart{ "Time per search depth", "log scale · quiescence depth " + std::to_string(context.options.quiescenceDepth), "Depth", "ms", true, {} };
	LineChart nodeChart{ "Nodes per search depth", "log scale · dashed = main search only", "Depth", "nodes", true, {} };
	Table table{ "How deep within " + formatTime(static_cast<double>(cap)) + " per search", { "Position", "Depth", "Time", "Nodes", "Speed", "Best move", "Stopped because" }, {}, {} };
	BarChart fixedDepth{ "Depth 4, wall time", "log scale", true, true, {}, ValueKind::MILLISECONDS };

	int shallow = 0;
	for (std::size_t index = 0; index < sweep.size(); ++index) {
		const SweepPosition& entry = sweep[index];
		const std::string name(entry.position->name);
		LineSeries time{ name, {}, toneFor(index), false };
		LineSeries nodes{ name, {}, toneFor(index), false };
		LineSeries mainNodes{ name + " (main)", {}, toneFor(index), true };
		for (const SearchRun& run : entry.runs) {
			if (!run.completed) continue;
			time.points.push_back({ static_cast<double>(run.depth), std::max(run.ms, 0.001) });
			nodes.points.push_back({ static_cast<double>(run.depth), std::max<double>(1, static_cast<double>(run.stats.totalNodes())) });
			mainNodes.points.push_back({ static_cast<double>(run.depth), std::max<double>(1, static_cast<double>(run.stats.mainNodes)) });
			const std::string id = "search." + slug(name) + ".d" + std::to_string(run.depth) + ".ms";
			result.metrics.push_back({ id, name + " depth " + std::to_string(run.depth), run.ms, "ms", true });
			if (run.depth == 4)
				fixedDepth.rows.push_back({ name, formatCount(static_cast<double>(run.stats.totalNodes())) + " nodes", run.ms, formatTime(run.ms), id, toneFor(index) });
		}
		const bool finishedDepth4 = std::any_of(entry.runs.begin(), entry.runs.end(), [](const SearchRun& run) { return run.depth == 4 && run.completed; });
		if (!finishedDepth4 && context.options.maxSearchDepth >= 4)
			fixedDepth.rows.push_back({ name, "not finished", static_cast<double>(cap), "> " + formatTime(static_cast<double>(cap)), "", Tone::RED });
		timeChart.series.push_back(time);
		nodeChart.series.push_back(nodes);
		nodeChart.series.push_back(mainNodes);

		const SearchRun* best = deepestCompleted(entry);
		const int depth = best ? best->depth : 0;
		if (depth < 4) ++shallow;
		result.metrics.push_back({ "search." + slug(name) + ".maxdepth", name + " depth reached", static_cast<double>(depth), "plies", false });
		BoardState board = boardFromFen(entry.position->fen);
		table.rows.push_back({ name, std::to_string(depth),
			best ? formatTime(best->ms) : "-",
			best ? formatCount(static_cast<double>(best->stats.totalNodes())) : "-",
			best && best->ms > 0 ? formatCount(static_cast<double>(best->stats.totalNodes()) / (best->ms / 1000)) + " n/s" : "-",
			best && best->bestMove ? fen::moveToUci(best->bestMove) + " (" + formatFixed(best->score, 2) + ")" : "-",
			entry.stopReason });
		table.rowStatus.push_back(depth >= 4 ? Status::PASS : Status::WARN);
	}
	if (!fixedDepth.rows.empty()) result.blocks.push_back(fixedDepth);
	result.blocks.push_back(timeChart);
	result.blocks.push_back(nodeChart);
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
	BarChart firstMove{ "Cutoffs on the first move", "main search, depth " + std::to_string(REFERENCE_DEPTH), false, false, {}, ValueKind::PERCENT };
	BarChart avgIndex{ "Moves tried until a cutoff", "average position of the cutoff move, depth " + std::to_string(REFERENCE_DEPTH), false, true, {}, ValueKind::DECIMAL };
	StackChart spread{ "Which move caused the cutoff", "main search, depth " + std::to_string(REFERENCE_DEPTH), {} };
	Table table{ "Details", { "Position", "Depth", "Cutoffs", "1st move", "Avg. index", "Quiescence 1st move", "Root best move was #" }, {}, {} };
	double weightedFirst = 0, cutoffSum = 0;
	for (const SweepPosition& entry : sweep) {
		const SearchRun* run = referenceRun(entry);
		if (!run || run->stats.mainCutoffs == 0) continue;
		const ProbeStats& s = run->stats;
		const std::string name(entry.position->name);
		const double first = static_cast<double>(s.mainFirstMoveCutoffs) / static_cast<double>(s.mainCutoffs);
		const double index = static_cast<double>(s.mainCutoffIndexSum) / static_cast<double>(s.mainCutoffs);
		const double qFirst = s.qCutoffs ? static_cast<double>(s.qFirstMoveCutoffs) / static_cast<double>(s.qCutoffs) : 0;
		weightedFirst += first * static_cast<double>(s.mainCutoffs);
		cutoffSum += static_cast<double>(s.mainCutoffs);

		firstMove.rows.push_back({ name, "depth " + std::to_string(run->depth), first * 100, formatPercent(first), "search.ordering." + slug(name) + ".first", Tone::BLUE });
		avgIndex.rows.push_back({ name, "depth " + std::to_string(run->depth), index, formatFixed(index, 2), "search.ordering." + slug(name) + ".index", Tone::LIGHT_BLUE });
		result.metrics.push_back({ "search.ordering." + slug(name) + ".first", name + " first-move cutoffs", first * 100, "%", false });
		result.metrics.push_back({ "search.ordering." + slug(name) + ".index", name + " avg. cutoff index", index, "", true });

		StackRow row{ name, "", formatCount(static_cast<double>(s.mainCutoffs)) + " cutoffs", {} };
		const char* labels[6] = { "1st", "2nd", "3rd", "4th", "5th", "6th+" };
		const Tone tones[6] = { Tone::BLUE, Tone::LIGHT_BLUE, Tone::GREY, Tone::LIGHT_GREY, Tone::ORANGE, Tone::RED };
		for (int i = 0; i < 6; ++i) row.segments.push_back({ labels[i], static_cast<double>(s.cutoffAtIndex[i]), tones[i] });
		spread.rows.push_back(row);

		table.rows.push_back({ name, std::to_string(run->depth), formatCount(static_cast<double>(s.mainCutoffs)), formatPercent(first), formatFixed(index, 2),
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
	result.blocks.push_back(table);
	result.quickBlocks.push_back(spread);
	result.status = overall >= 0.85 ? Status::PASS : (overall >= 0.7 ? Status::INFO : Status::WARN);
	result.summary = formatPercent(overall) + " of all main-search cutoffs happen on the first move";
	return result;
}

CheckResult checkTreeShape(Context& context) {
	CheckResult result;
	const std::vector<SweepPosition>& sweep = context.sweep();
	LineChart ebfChart{ "Effective branching factor", "nodes(depth) / nodes(depth − 1)", "Depth", "", false, {} };
	BarChart quiescenceShare{ "Quiescence share of the tree", "depth " + std::to_string(REFERENCE_DEPTH), false, true, {}, ValueKind::PERCENT };
	Table table{ "Tree shape at depth " + std::to_string(REFERENCE_DEPTH), { "Position", "Depth", "EBF", "Children per node", "Q-children per node", "Quiescence", "Seldepth", "Evals per node" }, {}, {} };
	double ebfSum = 0;
	int ebfCount = 0;
	for (std::size_t index = 0; index < sweep.size(); ++index) {
		const SweepPosition& entry = sweep[index];
		const std::string name(entry.position->name);
		LineSeries ebf{ name, {}, toneFor(index), false };
		double referenceEbf = 0;
		for (std::size_t i = 1; i < entry.runs.size(); ++i) {
			if (!entry.runs[i].completed || !entry.runs[i - 1].completed || entry.runs[i - 1].stats.totalNodes() == 0) continue;
			const double value = static_cast<double>(entry.runs[i].stats.totalNodes()) / static_cast<double>(entry.runs[i - 1].stats.totalNodes());
			ebf.points.push_back({ static_cast<double>(entry.runs[i].depth), value });
			if (entry.runs[i].depth == REFERENCE_DEPTH) referenceEbf = value;
		}
		ebfChart.series.push_back(ebf);
		if (referenceEbf > 0) {
			ebfSum += referenceEbf;
			++ebfCount;
			result.metrics.push_back({ "search.tree." + slug(name) + ".ebf", name + " effective branching factor", referenceEbf, "", true });
		}
		const SearchRun* run = referenceRun(entry);
		if (!run) continue;
		const ProbeStats& s = run->stats;
		const double total = std::max<double>(1, static_cast<double>(s.totalNodes()));
		const double qShare = static_cast<double>(s.quiescenceNodes) / total;
		const double children = s.mainInteriorNodes ? static_cast<double>(s.mainChildren) / static_cast<double>(s.mainInteriorNodes) : 0;
		const double qChildren = s.quietInteriorNodes ? static_cast<double>(s.quietChildren) / static_cast<double>(s.quietInteriorNodes) : 0;
		quiescenceShare.rows.push_back({ name, formatCount(static_cast<double>(s.quiescenceNodes)) + " of " + formatCount(total) + " nodes", qShare * 100, formatPercent(qShare), "search.tree." + slug(name) + ".qshare", Tone::GREY });
		result.metrics.push_back({ "search.tree." + slug(name) + ".qshare", name + " quiescence share", qShare * 100, "%", true });
		result.metrics.push_back({ "search.tree." + slug(name) + ".seldepth", name + " seldepth", static_cast<double>(s.selDepth), "plies", false });
		table.rows.push_back({ name, std::to_string(run->depth), referenceEbf > 0 ? formatFixed(referenceEbf, 1) : "-", formatFixed(children, 1), formatFixed(qChildren, 1),
			formatPercent(qShare, 0), std::to_string(s.selDepth), formatFixed(static_cast<double>(s.evaluations) / total, 2) });
		table.rowStatus.push_back(Status::INFO);
	}
	if (sweep.empty()) { result.status = Status::SKIPPED; result.summary = emptySweepSummary(); return result; }

	//the one number: branching factor from depth 4 to 5, averaged over the positions that got there
	const std::string pair = "depth " + std::to_string(REFERENCE_DEPTH - 1) + " → " + std::to_string(REFERENCE_DEPTH);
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
	result.blocks.push_back(ebfChart);
	result.blocks.push_back(quiescenceShare);
	result.blocks.push_back(table);
	result.quickBlocks.push_back(ebfChart);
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
	StackChart chart{ "Per position", "modelled, depth " + std::to_string(REFERENCE_DEPTH), {} };
	Table table{ "Per position", { "Position", "Measured" }, {}, {} };
	for (const Segment& segment : SEGMENTS) table.header.push_back(segment.label);
	Evaluator evaluator;
	bool orderingMeasured = true;
	double shareSum[SEGMENT_COUNT] = {};
	int positions = 0;

	for (const SweepPosition& entry : sweep) {
		const SearchRun* run = referenceRun(entry);
		if (!run || run->ms < 1) continue;
		context.report(std::string(entry.position->name));
		BoardState board = boardFromFen(entry.position->fen);
		const Position pos = board.getPosition();
		const ProbeStats& s = run->stats;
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
			SearchProbe probe(64, Clock::now() + std::chrono::hours(1), nullptr);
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
		const double measured = run->ms * 1e6;
		double modelled = 0;
		for (std::size_t i = 0; i + 1 < SEGMENT_COUNT; ++i) modelled += ns[i];
		ns[SEGMENT_COUNT - 1] = std::max(0.0, measured - modelled);
		const double whole = std::max(measured, modelled);	//the model can overshoot a little, never show more than 100%

		StackRow row{ std::string(entry.position->name), "depth " + std::to_string(run->depth), formatTime(run->ms), {} };
		std::vector<std::string> cells = { std::string(entry.position->name), formatTime(run->ms) };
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
	Table table{ "Same search twice", { "Position", "Depth", "Best move", "Score", "Nodes", "Same?" }, {}, {} };
	int differences = 0;
	for (const char* name : { "Start position", "Kiwipete", "Sicilian English Attack" }) {
		const auto& library = getTestPositions();
		const auto it = std::find_if(library.begin(), library.end(), [&](const TestPosition& p) { return p.name == name; });
		if (it == library.end() || context.cancelled()) continue;
		context.report(name);
		const BoardState board = boardFromFen(it->fen);
		const SearchRun a = runSearch(board, 3, context.options.quiescenceDepth, context.options.searchTimeCapMs, context.options.cancel);
		const SearchRun b = runSearch(board, 3, context.options.quiescenceDepth, context.options.searchTimeCapMs, context.options.cancel);
		if (!a.completed || !b.completed) {
			table.rows.push_back({ name, "3", "-", "-", "-", "didn't finish" });
			table.rowStatus.push_back(Status::SKIPPED);
			continue;
		}
		const bool same = a.bestMove == b.bestMove && a.score == b.score && a.stats.totalNodes() == b.stats.totalNodes();
		if (!same) ++differences;
		table.rows.push_back({ name, "3", fen::moveToUci(a.bestMove) + (a.bestMove == b.bestMove ? "" : " / " + fen::moveToUci(b.bestMove)),
			formatFixed(a.score, 2) + (a.score == b.score ? "" : " / " + formatFixed(b.score, 2)),
			formatCount(static_cast<double>(a.stats.totalNodes())) + (a.stats.totalNodes() == b.stats.totalNodes() ? "" : " / " + formatCount(static_cast<double>(b.stats.totalNodes()))),
			same ? "yes" : "no" });
		table.rowStatus.push_back(same ? Status::PASS : Status::FAIL);
	}
	result.blocks.push_back(table);
	result.status = differences ? Status::FAIL : Status::PASS;
	result.summary = differences ? std::to_string(differences) + " searches gave different results the second time" : "repeated searches are identical";
	return result;
}

} // !namespace flightschool
