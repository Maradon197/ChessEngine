#include <algorithm>
#include <random>
#include <set>

#include "AttackDetector.hpp"
#include "AttackTables.hpp"
#include "LegalMoveGenerator.hpp"
#include "PseudoLegalMoveGenerator.hpp"

#include "Fen.hpp"
#include "Internal.hpp"

namespace flightschool {

namespace {
	constexpr Move CASTLE_FLAG = Move{ 1 } << 12;
	constexpr Move EP_FLAG = Move{ 1 } << 13;
	constexpr Move PROMOTION_FLAG = Move{ 1 } << 14;
	constexpr Move CAPTURE_FLAG = Move{ 1 } << 18;

	int pieceAt(const Position& pos, Color color, Square sq) {
		for (int type = PAWN; type <= KING; ++type)
			if (pos.pieces[color][type] & (Bitboard{ 1 } << sq)) return type;
		return NONE;
	}
}

//random games from the test positions: lots of ordinary and odd positions without writing them by hand
std::vector<Position> randomPositions(int games, int maxPlies, unsigned seed) {
	std::mt19937 rng(seed);
	std::vector<Position> out;
	LegalMoveGenerator generator;
	const auto& library = getTestPositions();
	for (int game = 0; game < games; ++game) {
		BoardState board = boardFromFen(library[game % library.size()].fen);
		for (int ply = 0; ply < maxPlies; ++ply) {
			const Position pos = board.getPosition();
			const MoveList moves = generator.generateLegalMovesInPosition(pos, board);
			if (moves.count == 0) break;
			out.push_back(pos);
			board.makeMove(moves.moves[rng() % moves.count]);
		}
	}
	return out;
}

CheckResult checkPerft(Context& context) {
	CheckResult result;
	Table table{ "Perft results", { "Position", "Depth", "Expected", "Counted", "Time" }, {}, {} };
	int failures = 0, runs = 0;
	std::string firstFailure;
	for (const TestPosition& position : getTestPositions()) {
		if (position.perft.empty()) continue;
		double lastMs = 0;
		for (std::size_t index = 0; index < position.perft.size(); ++index) {
			const int depth = static_cast<int>(index) + 1;
			if (context.cancelled()) break;
			//the next depth costs about (moves per position) times the last one
			const double estimate = index == 0 ? 0 : lastMs * static_cast<double>(position.perft[index]) / static_cast<double>(position.perft[index - 1]);
			if (estimate > static_cast<double>(context.options.perftTimeCapMs)) {
				table.rows.push_back({ std::string(position.name), std::to_string(depth), formatCount(static_cast<double>(position.perft[index])), "skipped", "~" + formatTime(estimate) });
				table.rowStatus.push_back(Status::SKIPPED);
				break;
			}
			context.report(std::string(position.name) + " depth " + std::to_string(depth));
			BoardState board = boardFromFen(position.fen);
			const Clock::time_point start = Clock::now();
			const std::uint64_t nodes = perft(board, depth);
			lastMs = millisecondsSince(start);
			const bool ok = nodes == position.perft[index];
			++runs;
			if (!ok && failures++ == 0)
				firstFailure = std::string(position.name) + " depth " + std::to_string(depth) + ": expected " + std::to_string(position.perft[index]) + ", counted " + std::to_string(nodes);
			table.rows.push_back({ std::string(position.name), std::to_string(depth), std::to_string(position.perft[index]), std::to_string(nodes), formatTime(lastMs) });
			table.rowStatus.push_back(ok ? Status::PASS : Status::FAIL);
			if (!ok) break;	//deeper depths are wrong as well
		}
	}
	result.status = failures ? Status::FAIL : Status::PASS;
	result.summary = failures ? std::to_string(failures) + " of " + std::to_string(runs) + " perft counts are wrong"
		: "all " + std::to_string(runs) + " perft counts match";
	result.blocks.push_back(table);
	result.quickBlocks.push_back(Headline{ failures ? Status::FAIL : Status::PASS,
		failures ? firstFailure + (failures > 1 ? " (+" + std::to_string(failures - 1) + " more)" : "") : "all " + std::to_string(runs) + " perft counts match", {} });
	result.metrics.push_back({ "movegen.perft.failures", "Wrong perft counts", static_cast<double>(failures), "", true });
	return result;
}

CheckResult checkPerftSpeed(Context& context) {
	CheckResult result;
	BarChart chart{ "Perft speed", "leaf nodes per second, bulk counted", false, false, {}, ValueKind::PER_SECOND };
	double sum = 0;
	int count = 0;
	for (const TestPosition& position : getTestPositions()) {
		if (position.perft.empty() || context.cancelled()) continue;
		context.report(std::string(position.name));
		//deepest depth that stays well under the perft cap, at least ~150 ms worth of nodes
		int depth = 1;
		double ms = 0;
		std::uint64_t nodes = 0;
		while (true) {
			BoardState board = boardFromFen(position.fen);
			const Clock::time_point start = Clock::now();
			nodes = perft(board, depth);
			ms = millisecondsSince(start);
			const double branching = depth < static_cast<int>(position.perft.size()) ? static_cast<double>(position.perft[depth]) / static_cast<double>(position.perft[depth - 1]) : 35.0;
			if (ms > 150 || ms * branching > static_cast<double>(context.options.perftTimeCapMs) / 2 || depth >= 7 || context.cancelled()) break;
			++depth;
		}
		const double nps = static_cast<double>(nodes) / (ms / 1000.0);
		sum += nps;
		++count;
		const std::string id = "movegen.nps." + slug(position.name);
		chart.rows.push_back({ std::string(position.name), "depth " + std::to_string(depth) + ", " + formatCount(static_cast<double>(nodes)) + " leaves",
			nps, formatCount(nps) + "/s", id, Tone::BLUE });
		result.metrics.push_back({ id, std::string(position.name) + " perft speed", nps, "nodes/s", false });
	}
	if (count) {
		const double average = sum / count;
		result.metrics.push_back({ "movegen.nps.average", "Average perft speed", average, "nodes/s", false });
		result.summary = "average " + formatCount(average) + " leaf nodes per second";
		result.quickBlocks.push_back(Headline{ Status::INFO, "", { { "", average, formatCount(average) + " leaf nodes/s", "", ValueKind::PER_SECOND, false } } });
	}
	result.status = Status::INFO;
	result.blocks.push_back(chart);
	return result;
}

CheckResult checkMovegenComponents(Context& context) {
	CheckResult result;
	std::vector<Position> positions;
	for (const TestPosition& position : getTestPositions()) positions.push_back(boardFromFen(position.fen).getPosition());

	struct Component { std::string id, label, sublabel; double ns = 0; };
	std::vector<Component> components = {
		{ "legal", "Legal move list", "pseudo-legal + make, check test, unmake for every move" },
		{ "pseudo", "Pseudo-legal move list", "what the search generates per node" },
		{ "captures", "Captures-only list", "what quiescence generates per node" },
		{ "makeunmake", "makeMove + unmakeMove", "one move, averaged over all legal moves" },
		{ "incheck", "isInCheck", "side to move" },
		{ "attacked", "isSquareAttacked", "one square, averaged over the board" },
		{ "attackers", "attackersToSquare", "one square, averaged over the board" },
		{ "slider", "Slider attacks", "getRookAttacks + getBishopAttacks for one square" },
	};

	LegalMoveGenerator generator;
	double movesPerList = 0;
	for (const Position& pos : positions) {
		if (context.cancelled()) break;
		context.report(fen::build(pos).substr(0, 20) + "...");
		BoardState board;
		board.setPosition(pos);
		const MoveList legal = generator.generateLegalMovesInPosition(pos, board);
		const MoveList pseudo = getPseudoLegalMovesInPosition(pos);
		movesPerList += static_cast<double>(pseudo.count);
		const Color us = pos.side_to_move;
		const Bitboard own = pos.color_occupancy[us], enemy = pos.color_occupancy[!us];

		components[0].ns += nanosecondsPerCall([&] { sink(generator.generateLegalMovesInPosition(pos, board).count); }, 20);
		components[1].ns += nanosecondsPerCall([&] { sink(getPseudoLegalMovesInPosition(pos).count); }, 20);
		components[2].ns += nanosecondsPerCall([&] { sink(getPseudoLegalCapturesInPosition(pos).count); }, 20);
		if (legal.count) {
			components[3].ns += nanosecondsPerCall([&] {
				for (std::size_t i = 0; i < legal.count; ++i) { board.makeMove(legal.moves[i]); board.unmakeMove(); }
				sink(board.getPosition().total_occupancy);
			}, 20) / static_cast<double>(legal.count);
		}
		components[4].ns += nanosecondsPerCall([&] { sink(isInCheck(us, pos)); }, 10);
		components[5].ns += nanosecondsPerCall([&] { for (Square sq = 0; sq < 64; ++sq) sink(isSquareAttacked(sq, !us, pos)); }, 10) / 64;
		components[6].ns += nanosecondsPerCall([&] { for (Square sq = 0; sq < 64; ++sq) sink(attackersToSquare(sq, !us, pos)); }, 10) / 64;
		components[7].ns += nanosecondsPerCall([&] { for (Square sq = 0; sq < 64; ++sq) sink(getRookAttacks(sq, own, enemy) ^ getBishopAttacks(sq, own, enemy)); }, 10) / 64;
	}
	const double n = static_cast<double>(positions.size());
	BarChart chart{ "Cost per call", "averaged over " + std::to_string(positions.size()) + " positions · log scale", true, true, {}, ValueKind::NANOSECONDS };
	for (Component& component : components) {
		component.ns /= n;
		const std::string id = "movegen.ns." + component.id;
		chart.rows.push_back({ component.label, component.sublabel, component.ns, formatNs(component.ns), id,
			component.id == "legal" || component.id == "pseudo" || component.id == "captures" ? Tone::BLUE : Tone::LIGHT_BLUE });
		result.metrics.push_back({ id, component.label, component.ns, "ns", true });
	}
	result.blocks.push_back(chart);

	//the legality test is what a legal list costs on top of the pseudo-legal one
	const double legality = std::max(0.0, components[0].ns - components[1].ns);
	std::get<BarChart>(result.blocks.back()).rows.insert(std::get<BarChart>(result.blocks.back()).rows.begin() + 2,
		BarRow{ "Legality test", "legal list − pseudo-legal list", legality, formatNs(legality), "movegen.ns.legality", Tone::LIGHT_BLUE });
	result.metrics.push_back({ "movegen.ns.legality", "Legality test per list", legality, "ns", true });
	(void)movesPerList;
	result.status = Status::INFO;
	result.summary = "pseudo-legal list " + formatNs(components[1].ns) + ", legal list " + formatNs(components[0].ns) + ", make+unmake " + formatNs(components[3].ns);
	return result;
}

CheckResult checkCapturesOnly(Context& context) {
	CheckResult result;
	context.report("sampling positions");
	std::vector<Position> positions = randomPositions(60, 80, 1234);
	for (const TestPosition& position : getTestPositions()) positions.push_back(boardFromFen(position.fen).getPosition());

	int missingPositions = 0, extraPositions = 0, extraOnlyQuietPromotions = 0;
	Table table{ "Mismatches (first 8)", { "Position", "Missing in captures-only", "Extra in captures-only" }, {}, {} };
	for (const Position& pos : positions) {
		std::set<Move> expected, got;
		const MoveList full = getPseudoLegalMovesInPosition(pos);
		for (std::size_t i = 0; i < full.count; ++i)
			if (full.moves[i] & CAPTURE_FLAG) expected.insert(full.moves[i]);
		const MoveList captures = getPseudoLegalCapturesInPosition(pos);
		for (std::size_t i = 0; i < captures.count; ++i) got.insert(captures.moves[i]);
		if (expected == got) continue;

		std::string missing, extra;
		bool extrasAreQuietPromotions = true;
		for (Move m : expected) if (!got.count(m)) missing += fen::moveToUci(m) + " ";
		for (Move m : got) if (!expected.count(m)) {
			extra += fen::moveToUci(m) + " ";
			if (!(m & PROMOTION_FLAG) || (m & CAPTURE_FLAG)) extrasAreQuietPromotions = false;
		}
		if (!missing.empty()) ++missingPositions;
		if (!extra.empty()) { ++extraPositions; if (extrasAreQuietPromotions) ++extraOnlyQuietPromotions; }
		if (table.rows.size() < 8) {
			table.rows.push_back({ fen::build(pos), missing.empty() ? "-" : missing, extra.empty() ? "-" : extra });
			table.rowStatus.push_back(missing.empty() ? Status::WARN : Status::FAIL);
		}
	}
	const int realExtras = extraPositions - extraOnlyQuietPromotions;
	if (missingPositions || realExtras) {
		result.status = Status::FAIL;
		result.summary = std::to_string(missingPositions) + " positions miss captures, " + std::to_string(realExtras) + " have extra non-captures (of " + std::to_string(positions.size()) + ")";
	} else if (extraOnlyQuietPromotions) {
		result.status = Status::WARN;
		result.summary = "matches, except quiet promotions are included in " + std::to_string(extraOnlyQuietPromotions) + " positions (fine if on purpose)";
	} else {
		result.status = Status::PASS;
		result.summary = "identical to the capture-flagged moves of the full generator in all " + std::to_string(positions.size()) + " positions";
	}
	if (!table.rows.empty()) result.blocks.push_back(table);
	return result;
}

CheckResult checkMoveFlags(Context& context) {
	CheckResult result;
	context.report("sampling positions");
	const std::vector<Position> positions = randomPositions(60, 80, 99);
	LegalMoveGenerator generator;
	struct FlagCount { const char* name; int wrong = 0; std::string example; };
	FlagCount flags[4] = { { "capture", 0, "" }, { "en passant", 0, "" }, { "castle", 0, "" }, { "promotion", 0, "" } };
	std::uint64_t checked = 0;
	for (const Position& pos : positions) {
		BoardState board;
		board.setPosition(pos);
		const MoveList moves = generator.generateLegalMovesInPosition(pos, board);
		const Color us = pos.side_to_move;
		for (std::size_t i = 0; i < moves.count; ++i) {
			const Move m = moves.moves[i];
			const Square from = m & 0x3f, to = (m >> 6) & 0x3f;
			const int mover = pieceAt(pos, us, from);
			const bool ep = mover == PAWN && to == pos.ep_square && (from % 8) != (to % 8);
			const bool capture = pieceAt(pos, !us, to) != NONE || ep;
			const bool castle = mover == KING && (to == from + 2 || from == to + 2);
			const bool promotion = mover == PAWN && (to >= 56 || to < 8);
			const bool expected[4] = { capture, ep, castle, promotion };
			const bool actual[4] = { (m & CAPTURE_FLAG) != 0, (m & EP_FLAG) != 0, (m & CASTLE_FLAG) != 0, (m & PROMOTION_FLAG) != 0 };
			for (int f = 0; f < 4; ++f) {
				if (expected[f] == actual[f]) continue;
				if (flags[f].wrong++ == 0)
					flags[f].example = fen::moveToUci(m) + " in " + fen::build(pos) + (actual[f] ? " (flag set, shouldn't be)" : " (flag missing)");
			}
			++checked;
		}
	}
	Table table{ "Flag errors", { "Flag", "Wrong", "First example" }, {}, {} };
	int total = 0;
	for (const FlagCount& flag : flags) {
		table.rows.push_back({ flag.name, std::to_string(flag.wrong), flag.example.empty() ? "-" : flag.example });
		table.rowStatus.push_back(flag.wrong ? Status::FAIL : Status::PASS);
		total += flag.wrong;
	}
	result.blocks.push_back(table);
	result.status = total ? Status::FAIL : Status::PASS;
	result.summary = (total ? std::to_string(total) + " wrong flags" : "all flags right") + std::string(" in ") + formatCount(static_cast<double>(checked)) + " legal moves of " + std::to_string(positions.size()) + " positions";
	return result;
}

} // !namespace flightschool
