#include <algorithm>
#include <cmath>

#include "LegalMoveGenerator.hpp"
#include "MoveNotation.hpp"

#include "Fen.hpp"
#include "Internal.hpp"

namespace flightschool {

namespace {
	std::string san(const BoardState& board, Move move) {
		if (move == 0) return "(none)";
		return MoveNotation::buildMoveString(move, board.getPosition());
	}

	template <typename List>
	bool contains(const List& list, const std::string& value) {
		return std::find(list.begin(), list.end(), value) != list.end();
	}
}

CheckResult checkTactics(Context& context) {
	CheckResult result;
	Table table{ "Test positions", { "Position", "Theme", "Wanted", "Engine's choice by depth", "Solved at", "Time to solve" }, {}, {} };
	BarChart chart{ "Time to solve", "log scale · first depth that plays a right move (and keeps it) · tick = previous run", true, true, {}, ValueKind::MILLISECONDS };
	int failed = 0, late = 0, solvedCount = 0, required = 0;
	for (const TacticPosition& tactic : getTacticPositions()) {
		if (context.cancelled()) break;
		const BoardState board = boardFromFen(tactic.fen);
		if (!tactic.stretch) ++required;
		std::string wanted;
		for (std::string_view uci : tactic.bestMoves) {
			BoardState copy = board;
			const std::optional<Move> move = findLegalMove(copy, uci);
			wanted += (wanted.empty() ? "" : ", ") + (move ? san(board, *move) : std::string(uci) + "?");
		}
		if (tactic.bestMoves.empty()) {
			for (std::string_view uci : tactic.avoidMoves) {
				BoardState copy = board;
				const std::optional<Move> move = findLegalMove(copy, uci);
				wanted += (wanted.empty() ? "not " : ", ") + (move ? san(board, *move) : std::string(uci));
			}
		}

		std::string choices;
		int solvedAt = 0;
		double solvedMs = 0, spentMs = 0;
		bool finalRight = false, anyCompleted = false;
		const int lastDepth = std::min(context.options.maxSearchDepth, tactic.stretch ? context.options.maxSearchDepth : tactic.expectedDepth + 2);
		for (int depth = 1; depth <= lastDepth; ++depth) {
			context.report(std::string(tactic.name) + ", depth " + std::to_string(depth));
			const SearchRun run = runSearch(board, depth, context.options.quiescenceDepth, context.options.searchTimeCapMs, context.options.cancel);
			spentMs += run.ms;
			if (!run.completed) { choices += " · d" + std::to_string(depth) + " timeout"; break; }
			anyCompleted = true;
			const std::string uci = fen::moveToUci(run.bestMove);
			const bool right = (tactic.bestMoves.empty() || contains(tactic.bestMoves, uci)) && !contains(tactic.avoidMoves, uci) && run.bestMove != 0;
			choices += (choices.empty() ? "" : " · ") + std::string("d") + std::to_string(depth) + " " + san(board, run.bestMove) + (right ? " ✓" : "");
			if (right && !finalRight) { solvedAt = depth; solvedMs = spentMs; }
			if (!right) solvedAt = 0;
			finalRight = right;
			if (finalRight && depth >= std::max(solvedAt + 1, 2) && depth >= tactic.expectedDepth) break;	//solved and confirmed one depth deeper
		}
		//a stretch position "solved" far above its real depth is luck (the eval happens to like the move), not insight
		const bool lucky = anyCompleted && finalRight && tactic.stretch && solvedAt + 6 < tactic.expectedDepth;
		const bool solved = anyCompleted && finalRight && !lucky;
		Status status = Status::PASS;
		if (!solved) status = tactic.stretch ? Status::INFO : Status::FAIL;
		else if (solvedAt > tactic.expectedDepth) status = Status::WARN;
		if (status == Status::FAIL) ++failed;
		if (status == Status::WARN) ++late;
		if (solved) ++solvedCount;
		const std::string id = "tactics." + slug(tactic.name) + ".ms";
		if (solved) {
			chart.rows.push_back({ std::string(tactic.name), "depth " + std::to_string(solvedAt), std::max(solvedMs, 0.001), formatTime(solvedMs), id, Tone::GREEN });
			result.metrics.push_back({ id, std::string(tactic.name) + " time to solve", solvedMs, "ms", true });
		} else {
			chart.rows.push_back({ std::string(tactic.name), lucky ? "right move, too shallow to know why" : (tactic.stretch ? "stretch goal" : "not solved"), std::max(spentMs, 0.001), lucky ? "lucky" : "unsolved", "", tactic.stretch ? Tone::GREY : Tone::RED });
		}
		table.rows.push_back({ std::string(tactic.name) + (tactic.stretch ? " (stretch)" : ""), std::string(tactic.theme), wanted, choices,
			solved ? "depth " + std::to_string(solvedAt) + (solvedAt > tactic.expectedDepth ? " (expected " + std::to_string(tactic.expectedDepth) + ")" : "")
				: (lucky ? "lucky at depth " + std::to_string(solvedAt) + ", needs ~" + std::to_string(tactic.expectedDepth) : "-"),
			solved ? formatTime(solvedMs) : "-" });
		table.rowStatus.push_back(status);
	}
	result.metrics.push_back({ "tactics.solved", "Tactics solved", static_cast<double>(solvedCount), "", false });
	result.blocks.push_back(chart);
	result.blocks.push_back(table);
	result.blocks.push_back(Note{ "Each position is searched at depth 1, 2, ... until a right move is found and confirmed one depth deeper. "
		"'Expected' is the depth plain alpha-beta with quiescence needs; solving later points at the horizon, e.g. mate and stalemate are only "
		"recognised above it." });
	result.status = failed ? Status::FAIL : (late ? Status::WARN : Status::PASS);
	result.summary = std::to_string(solvedCount) + " solved, " + std::to_string(failed) + " of " + std::to_string(required) + " required ones missed"
		+ (late ? ", " + std::to_string(late) + " found later than expected" : "");
	return result;
}

CheckResult checkMateScores(Context& context) {
	CheckResult result;
	//the score a mate should get, see Searcher: a mate found at ply p scores MATE + p for the mated side
	struct Case { const char* name; const char* fen; int depth; double expected; const char* why; };
	const double mateIn1 = -SearchLimits::MATE - 1, mateIn2 = -SearchLimits::MATE - 3;
	const std::vector<Case> cases = {
		{ "Mate in 1", "6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1", 2, mateIn1, "+(−MATE − 1): mated one ply after the root" },
		{ "Mate in 1, deeper search", "6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1", 4, mateIn1, "a deeper search must still prefer the fastest mate" },
		{ "Mate in 2", "7k/8/8/8/8/8/R7/1R5K w - - 0 1", 4, mateIn2, "+(−MATE − 3)" },
		{ "Stalemate trap", "7k/5Q2/6K1/8/8/8/8/8 w - - 0 1", 2, mateIn1, "mate available, stalemates must score 0" },
		{ "Root is checkmate", "rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3", 2, SearchLimits::MATE, "no legal moves and in check" },
		{ "Root is stalemate", "7k/5Q2/6K1/8/8/8/8/8 b - - 0 1", 2, 0, "no legal moves, not in check" },
	};
	Table table{ "Scores the search reports", { "Case", "Depth", "Expected", "Got", "Move", "Meaning" }, {}, {} };
	int wrong = 0, rootIssues = 0;
	for (const Case& c : cases) {
		if (context.cancelled()) break;
		const BoardState board = boardFromFen(c.fen);
		const SearchRun run = runSearch(board, c.depth, context.options.quiescenceDepth, context.options.searchTimeCapMs, context.options.cancel);
		const bool ok = run.completed && std::abs(run.score - c.expected) < 0.01;
		const bool rootCase = std::string(c.name).rfind("Root", 0) == 0;
		if (!ok) (rootCase ? rootIssues : wrong)++;
		table.rows.push_back({ c.name, std::to_string(c.depth), formatFixed(c.expected, 0), run.completed ? formatFixed(run.score, 2) : "timeout",
			fen::moveToUci(run.bestMove), c.why });
		table.rowStatus.push_back(ok ? Status::PASS : (rootCase ? Status::WARN : Status::FAIL));
	}
	result.blocks.push_back(table);
	if (rootIssues)
		result.blocks.push_back(Note{ "The root of searchPosition doesn't check for a finished game: with no legal moves it returns MINUS_INFINITY and no move. "
			"The GUI never searches a finished game, so this only matters once something else (UCI, self-play) calls the search." });
	result.status = wrong ? Status::FAIL : (rootIssues ? Status::WARN : Status::PASS);
	result.summary = wrong ? std::to_string(wrong) + " mate scores are wrong"
		: (rootIssues ? "mate scores right; game-over at the root isn't handled (" + std::to_string(rootIssues) + " cases)" : "all mate scores right");
	return result;
}

} // !namespace flightschool
