#include "FlightSchool.hpp"

#include <algorithm>
#include <ctime>
#include <exception>
#include <filesystem>

#include "Internal.hpp"
#include "Report.hpp"
#include "RheaVersion.hpp"

namespace flightschool {

namespace {
	struct CheckEntry { CheckInfo info; CheckFunction function; };

	const std::vector<CheckEntry>& registry() {
		static const std::vector<CheckEntry> entries = {
			{ { "movegen.perft", "Move generation", "Perft correctness", "Counts all legal move sequences in 6 reference positions and compares with the known numbers" }, checkPerft },
			{ { "movegen.speed", "Move generation", "Perft speed", "Leaf nodes per second for the perft positions" }, checkPerftSpeed },
			{ { "movegen.components", "Move generation", "Component timing", "Cost per call of move lists, make/unmake and attack lookups" }, checkMovegenComponents },
			{ { "movegen.captures", "Move generation", "Captures-only generator", "Quiescence's capture list must equal the capture-flagged moves of the full list" }, checkCapturesOnly },
			{ { "movegen.flags", "Move generation", "Move flags", "Capture, en passant, castle and promotion bits match the board (move ordering relies on them)" }, checkMoveFlags },

			{ { "rules.makeunmake", "Rules & board", "Make / unmake", "Random games: unmake restores every position, the board stays consistent" }, checkMakeUnmake },
			{ { "rules.gameend", "Rules & board", "Game end detection", "Checkmate, stalemate, insufficient material, fifty moves, threefold" }, checkGameEnd },
			{ { "rules.fen", "Rules & board", "FEN round trip", "Flight School's own FEN parser (everything else uses it)" }, checkFenRoundTrip },

			{ { "eval.speed", "Evaluation", "Evaluation speed", "Nanoseconds per overallScore call" }, checkEvalSpeed },
			{ { "eval.symmetry", "Evaluation", "Colour symmetry", "Mirrored positions with colours swapped must score the same" }, checkEvalSymmetry },
			{ { "eval.sanity", "Evaluation", "Sanity", "Material and balance expectations, scores of the library positions" }, checkEvalSanity },
			{ { "eval.rawvalues", "Evaluation", "Shared raw values", "The raw values the search uses must equal those of the single component functions" }, checkAllRawValues },
			{ { "eval.principles", "Evaluation", "Principles", "Which principles are implemented, their range and cost" }, checkPrinciples },

			{ { "search.depth", "Search", "Depth and time", "Time to depth, nodes per iteration and speed of one iterative deepening search per position" }, checkSearchDepth },
			{ { "search.iterations", "Search", "Iterations", "What the iterative deepening costs: earlier iterations, the cut-off one, how the best move develops" }, checkIterations },
			{ { "search.ordering", "Search", "Move ordering", "How often the first move causes the cutoff, moves tried until a cutoff" }, checkMoveOrdering },
			{ { "search.tree", "Search", "Tree shape", "Effective branching factor, quiescence share, seldepth" }, checkTreeShape },
			{ { "search.split", "Search", "Where time goes", "Modelled split of search time into evaluation, move generation, make/unmake and the rest" }, checkTimeSplit },
			{ { "search.determinism", "Search", "Determinism", "The same search twice gives the same move, score and node count" }, checkDeterminism },

			{ { "tactics.suite", "Tactics", "Tactics suite", "Mates, forks, hanging and poisoned material: found, and at which depth" }, checkTactics },
			{ { "tactics.mates", "Tactics", "Mate scores", "Mate distance in the score, stalemate is 0, game over at the root" }, checkMateScores },
		};
		return entries;
	}

	std::string timeString(const char* format) {
		const std::time_t now = std::time(nullptr);
		std::tm local{};
#ifdef _WIN32
		localtime_s(&local, &now);
#else
		localtime_r(&now, &local);
#endif
		char buffer[64];
		std::strftime(buffer, sizeof buffer, format, &local);
		return buffer;
	}

	std::string compilerName() {
#if defined(_MSC_VER)
		return "MSVC " + std::to_string(_MSC_VER);
#elif defined(__clang__)
		return "clang " + std::to_string(__clang_major__) + "." + std::to_string(__clang_minor__);
#elif defined(__GNUC__)
		return "gcc " + std::to_string(__GNUC__) + "." + std::to_string(__GNUC_MINOR__);
#else
		return "unknown compiler";
#endif
	}
}

const std::vector<CheckInfo>& listChecks() {
	static const std::vector<CheckInfo> infos = [] {
		std::vector<CheckInfo> out;
		for (const CheckEntry& entry : registry()) out.push_back(entry.info);
		return out;
	}();
	return infos;
}

const std::set<std::string>& quickChecks() {
	static const std::set<std::string> ids = { "movegen.perft", "movegen.speed", "search.ordering", "search.tree", "search.split", "search.iterations" };
	return ids;
}

std::vector<std::string> listCategories() {
	std::vector<std::string> out;
	for (const CheckInfo& info : listChecks())
		if (std::find(out.begin(), out.end(), info.category) == out.end()) out.push_back(info.category);
	return out;
}

RunOutput run(const Options& options) {
	RunOutput output;
	RunInfo& info = output.info;
	info.startedAt = timeString("%Y-%m-%d %H:%M:%S");
	info.fileStamp = timeString("%Y-%m-%d_%H-%M-%S");
#ifdef NDEBUG
	info.buildType = "Release";
#else
	info.buildType = "Debug (timings are not meaningful)";
#endif
	info.compiler = compilerName();
	info.engine = rhea::getFullName();
	info.searchTimeCapMs = options.searchTimeCapMs;
	info.maxSearchDepth = options.maxSearchDepth;
	info.quiescenceDepth = options.quiescenceDepth;
	info.quick = options.quick;

	std::vector<const CheckEntry*> chosen;
	for (const CheckEntry& entry : registry()) {
		const bool wanted = options.quick ? quickChecks().count(entry.info.id) > 0
			: (options.checks.empty() ? entry.info.defaultOn : options.checks.count(entry.info.id) > 0);
		if (wanted) chosen.push_back(&entry);
	}

	Context context(options, static_cast<int>(chosen.size()));
	const Clock::time_point start = Clock::now();
	for (std::size_t i = 0; i < chosen.size(); ++i) {
		const CheckEntry& entry = *chosen[i];
		CheckResult result;
		if (context.cancelled()) {
			result.status = Status::SKIPPED;
			result.summary = "cancelled";
		} else {
			context.beginCheck(static_cast<int>(i), entry.info.title);
			const Clock::time_point checkStart = Clock::now();
			try {
				result = entry.function(context);
			} catch (const std::exception& error) {
				result = CheckResult{};
				result.status = Status::FAIL;
				result.summary = std::string("crashed: ") + error.what();
			}
			result.seconds = millisecondsSince(checkStart) / 1000;
		}
		result.id = entry.info.id;
		result.category = entry.info.category;
		result.title = entry.info.title;
		output.results.push_back(std::move(result));
	}
	info.totalSeconds = millisecondsSince(start) / 1000;
	info.cancelled = context.cancelled();

	if (options.progress) options.progress("Writing the report", 1.0);
	writeReport(options.reportRoot, output);
	if (options.progress) options.progress("Done", 1.0);
	return output;
}

} // !namespace flightschool
