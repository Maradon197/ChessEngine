#include <algorithm>
#include <cmath>

#include "Evaluator.hpp"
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

	LineChart timeChart{ "Time per search depth", "log scale · each depth is a fresh search (no iterative deepening yet) · quiescence depth "
		+ std::to_string(context.options.quiescenceDepth), "Depth", "ms", true, {} };
	LineChart nodeChart{ "Nodes per search depth", "log scale · solid = all nodes, dashed = main search only (without quiescence)", "Depth", "nodes", true, {} };
	Table table{ "How deep within " + formatTime(static_cast<double>(cap)) + " per search", { "Position", "Depth", "Time", "Nodes", "Speed", "Best move", "Stopped because" }, {}, {} };
	BarChart fixedDepth{ "Depth 4, wall time", "log scale · bar = now, tick = previous run", true, true, {}, ValueKind::MILLISECONDS };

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
	BarChart firstMove{ "Cutoffs on the first move", "main search at depth " + std::to_string(REFERENCE_DEPTH) + " · strong engines are above 90% · tick = previous run", false, false, {}, ValueKind::PERCENT };
	BarChart avgIndex{ "Moves tried until a cutoff", "average position of the cutoff move (1 = perfect ordering)", false, true, {}, ValueKind::DECIMAL };
	StackChart spread{ "Which move caused the cutoff", "share of main-search cutoffs by the 1st, 2nd, ... move", {} };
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
	result.blocks.push_back(Note{ "A cutoff on the first move means the move ordering put a refutation first. Every extra move tried before the cutoff "
		"is a whole subtree searched for nothing. Killer moves, a history heuristic and the hash move from a transposition table are the usual next steps." });
	result.status = overall >= 0.85 ? Status::PASS : (overall >= 0.7 ? Status::INFO : Status::WARN);
	result.summary = formatPercent(overall) + " of all main-search cutoffs happen on the first move";
	return result;
}

CheckResult checkTreeShape(Context& context) {
	CheckResult result;
	const std::vector<SweepPosition>& sweep = context.sweep();
	LineChart ebfChart{ "Effective branching factor", "nodes(depth) / nodes(depth − 1) · perfect alpha-beta ≈ √(legal moves)", "Depth", "", false, {} };
	BarChart quiescenceShare{ "Quiescence share of the tree", "at depth " + std::to_string(REFERENCE_DEPTH) + " · tick = previous run", false, true, {}, ValueKind::PERCENT };
	Table table{ "Tree shape at depth " + std::to_string(REFERENCE_DEPTH), { "Position", "Depth", "EBF", "Children per node", "Q-children per node", "Quiescence", "Seldepth", "Evals per node" }, {}, {} };
	for (std::size_t index = 0; index < sweep.size(); ++index) {
		const SweepPosition& entry = sweep[index];
		const std::string name(entry.position->name);
		LineSeries ebf{ name, {}, toneFor(index), false };
		double lastEbf = 0;
		for (std::size_t i = 1; i < entry.runs.size(); ++i) {
			if (!entry.runs[i].completed || !entry.runs[i - 1].completed || entry.runs[i - 1].stats.totalNodes() == 0) continue;
			lastEbf = static_cast<double>(entry.runs[i].stats.totalNodes()) / static_cast<double>(entry.runs[i - 1].stats.totalNodes());
			ebf.points.push_back({ static_cast<double>(entry.runs[i].depth), lastEbf });
		}
		ebfChart.series.push_back(ebf);
		const SearchRun* run = referenceRun(entry);
		if (!run) continue;
		const ProbeStats& s = run->stats;
		const double total = std::max<double>(1, static_cast<double>(s.totalNodes()));
		const double qShare = static_cast<double>(s.quiescenceNodes) / total;
		const double children = s.mainInteriorNodes ? static_cast<double>(s.mainChildren) / static_cast<double>(s.mainInteriorNodes) : 0;
		const double qChildren = s.quietInteriorNodes ? static_cast<double>(s.quietChildren) / static_cast<double>(s.quietInteriorNodes) : 0;
		quiescenceShare.rows.push_back({ name, formatCount(static_cast<double>(s.quiescenceNodes)) + " of " + formatCount(total) + " nodes", qShare * 100, formatPercent(qShare), "search.tree." + slug(name) + ".qshare", Tone::GREY });
		result.metrics.push_back({ "search.tree." + slug(name) + ".qshare", name + " quiescence share", qShare * 100, "%", true });
		if (lastEbf > 0) result.metrics.push_back({ "search.tree." + slug(name) + ".ebf", name + " effective branching factor", lastEbf, "", true });
		result.metrics.push_back({ "search.tree." + slug(name) + ".seldepth", name + " seldepth", static_cast<double>(s.selDepth), "plies", false });
		table.rows.push_back({ name, std::to_string(run->depth), lastEbf > 0 ? formatFixed(lastEbf, 1) : "-", formatFixed(children, 1), formatFixed(qChildren, 1),
			formatPercent(qShare, 0), std::to_string(s.selDepth), formatFixed(static_cast<double>(s.evaluations) / total, 2) });
		table.rowStatus.push_back(Status::INFO);
	}
	if (sweep.empty()) { result.status = Status::SKIPPED; result.summary = emptySweepSummary(); return result; }
	result.blocks.push_back(ebfChart);
	result.blocks.push_back(quiescenceShare);
	result.blocks.push_back(table);
	result.blocks.push_back(Note{ "Children per node: moves actually searched at a node above the horizon before it returned (cutoffs make this small). "
		"Seldepth: the deepest ply reached including quiescence. EBF jumps between odd and even depths are normal for alpha-beta." });
	result.status = Status::INFO;
	double ebfSum = 0; int ebfCount = 0;
	for (const Metric& metric : result.metrics) if (metric.id.size() > 4 && metric.id.compare(metric.id.size() - 4, 4, ".ebf") == 0) { ebfSum += metric.value; ++ebfCount; }
	result.summary = ebfCount ? "effective branching factor ~" + formatFixed(ebfSum / ebfCount, 1) + " at the deepest finished depths" : "not enough depths for a branching factor";
	return result;
}

CheckResult checkTimeSplit(Context& context) {
	CheckResult result;
	const std::vector<SweepPosition>& sweep = context.sweep();
	StackChart chart{ "Where search time goes", "modelled: counted calls × measured cost per call, the rest is everything not measured separately", {} };
	Table table{ "Model inputs", { "Position", "Depth", "Evaluations", "Full move lists", "Capture lists (min.)", "Moves made", "Measured", "Explained" }, {}, {} };
	Evaluator evaluator;
	for (const SweepPosition& entry : sweep) {
		const SearchRun* run = referenceRun(entry);
		if (!run || run->ms < 1) continue;
		context.report(std::string(entry.position->name));
		BoardState board = boardFromFen(entry.position->fen);
		const Position pos = board.getPosition();
		const ProbeStats& s = run->stats;
		//costs measured on this position (deeper nodes look a bit different, good enough for a split)
		const double evalNs = nanosecondsPerCall([&] { benchmarkSink += static_cast<std::uint64_t>(evaluator.overallScore(pos) * 100); }, 10);
		const double genNs = nanosecondsPerCall([&] { benchmarkSink += getPseudoLegalMovesInPosition(pos).count; }, 10);
		const double captureNs = nanosecondsPerCall([&] { benchmarkSink += getPseudoLegalCapturesInPosition(pos).count; }, 10);
		const MoveList pseudo = getPseudoLegalMovesInPosition(pos);
		double makeNs = 0;
		if (pseudo.count) {
			makeNs = nanosecondsPerCall([&] {
				for (std::size_t i = 0; i < pseudo.count; ++i) { board.makeMove(pseudo.moves[i]); board.unmakeMove(); }
			}, 10) / static_cast<double>(pseudo.count);
		}
		const double totalNs = run->ms * 1e6;
		const double eval = static_cast<double>(s.evaluations) * evalNs;
		const double gen = static_cast<double>(s.fullGenerations) * genNs + static_cast<double>(s.quietInteriorNodes) * captureNs;
		const double make = static_cast<double>(s.totalNodes()) * makeNs;
		const double rest = std::max(0.0, totalNs - eval - gen - make);
		chart.rows.push_back({ std::string(entry.position->name), "depth " + std::to_string(run->depth), "eval " + formatPercent(eval / totalNs, 0),
			{ { "Evaluation", eval, Tone::GREY }, { "Move generation", gen, Tone::BLUE }, { "Make / unmake", make, Tone::LIGHT_BLUE },
			  { "Ordering, legality tests, rest", rest, Tone::RED } } });
		result.metrics.push_back({ "search.split." + slug(entry.position->name) + ".eval", std::string(entry.position->name) + " eval share", eval / totalNs * 100, "%", false });
		table.rows.push_back({ std::string(entry.position->name), std::to_string(run->depth), formatCount(static_cast<double>(s.evaluations)), formatCount(static_cast<double>(s.fullGenerations)),
			formatCount(static_cast<double>(s.quietInteriorNodes)), formatCount(static_cast<double>(s.totalNodes())), formatTime(run->ms),
			formatPercent(std::min(1.0, (eval + gen + make) / totalNs), 0) });
		table.rowStatus.push_back(Status::INFO);
	}
	if (chart.rows.empty()) { result.status = Status::SKIPPED; result.summary = emptySweepSummary(); return result; }
	result.blocks.push_back(chart);
	result.blocks.push_back(table);
	result.blocks.push_back(Note{ "The red part is mostly move ordering (givesCheck copies the position for every move) and the legality test on pseudo-legal moves "
		"(make, check test, unmake for moves that turn out illegal). A profiler gives the exact split; this is the quick version that runs every time." });
	result.status = Status::INFO;
	double evalShare = 0;
	for (const Metric& metric : result.metrics) evalShare += metric.value;
	result.summary = "evaluation is ~" + formatFixed(evalShare / static_cast<double>(result.metrics.size()), 0) + "% of search time, the rest is the tree itself";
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
	result.blocks.push_back(Note{ "A search must give the same answer for the same input. Uninitialised variables or state leaking between searches show up here first; "
		"once there is a transposition table, clear it between the two runs." });
	result.status = differences ? Status::FAIL : Status::PASS;
	result.summary = differences ? std::to_string(differences) + " searches gave different results the second time" : "repeated searches are identical";
	return result;
}

} // !namespace flightschool
