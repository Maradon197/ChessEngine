#include <algorithm>
#include <cmath>
#include <limits>

#include "Evaluator.hpp"
#include "ComponentRegistry.hpp"
#include "AllRawValues.hpp"
#include "PrincipleRegistry.hpp"

#include "Fen.hpp"
#include "Internal.hpp"

namespace flightschool {

CheckResult checkEvalSpeed(Context& context) {
	CheckResult result;
	Evaluator evaluator;
	BarChart chart{ "Evaluator::overallScore per call", "", false, true, {}, ValueKind::NANOSECONDS };
	double sum = 0;
	int count = 0;
	for (const TestPosition& position : getTestPositions()) {
		if (context.cancelled()) break;
		const Position pos = boardFromFen(position.fen).getPosition();
		const double ns = nanosecondsPerCall([&] { sink(static_cast<std::uint64_t>(evaluator.overallScore(pos) * 100)); }, 25);
		const std::string id = "eval.ns." + slug(position.name);
		chart.rows.push_back({ std::string(position.name), BB::popCount(pos.total_occupancy) > 0 ? std::to_string(BB::popCount(pos.total_occupancy)) + " pieces" : "",
			ns, formatNs(ns), id, Tone::GREY });
		result.metrics.push_back({ id, std::string(position.name) + " eval time", ns, "ns", true });
		sum += ns;
		++count;
	}
	const double average = count ? sum / count : 0;
	result.metrics.push_back({ "eval.ns.average", "Average eval time", average, "ns", true });
	result.blocks.push_back(chart);
	result.status = Status::INFO;
	result.summary = "average " + formatNs(average) + " per evaluation, ~" + formatCount(1e9 / std::max(average, 1e-9)) + " evaluations per second";
	return result;
}

CheckResult checkEvalSymmetry(Context& context) {
	CheckResult result;
	context.report("sampling positions");
	Evaluator evaluator;
	std::vector<Position> positions = randomPositions(40, 80, 31337);
	for (const TestPosition& position : getTestPositions()) positions.push_back(boardFromFen(position.fen).getPosition());
	double worst = 0;
	int asymmetric = 0;
	Table table{ "Asymmetric positions (first 8)", { "Position", "Score", "Mirrored score" }, {}, {} };
	for (const Position& pos : positions) {
		const EvalValue a = evaluator.overallScore(pos);
		const EvalValue b = evaluator.overallScore(fen::mirror(pos));
		const double difference = std::abs(static_cast<double>(a) - static_cast<double>(b));
		worst = std::max(worst, difference);
		if (difference > 0.005) {
			++asymmetric;
			if (table.rows.size() < 8) {
				table.rows.push_back({ fen::build(pos), formatFixed(a, 2), formatFixed(b, 2) });
				table.rowStatus.push_back(Status::FAIL);
			}
		}
	}
	result.status = asymmetric ? Status::FAIL : Status::PASS;
	result.summary = asymmetric ? std::to_string(asymmetric) + " of " + std::to_string(positions.size()) + " positions score differently for the other colour (worst gap " + formatFixed(worst, 2) + " pawns)"
		: "all " + std::to_string(positions.size()) + " positions score the same with colours swapped";
	if (!table.rows.empty()) result.blocks.push_back(table);
	return result;
}

CheckResult checkEvalSanity(Context&) {
	CheckResult result;
	Evaluator evaluator;
	struct Expectation { const char* name; const char* fen; double min, max; };	//white's view, pawns
	const std::vector<Expectation> expectations = {
		{ "Start position is about equal", fen::START, -0.35, 0.75 },	//includes the bonus for the side to move
		{ "White up a queen", "4k3/8/8/8/8/8/8/3QK3 w - - 0 1", 5, 100 },
		{ "Black up a queen, white to move", "3qk3/8/8/8/8/8/8/4K3 w - - 0 1", -100, -5 },
		{ "Black up a queen, black to move", "3qk3/8/8/8/8/8/8/4K3 b - - 0 1", -100, -5 },
		{ "Extra pawn is worth roughly a pawn", "4k3/pppp4/8/8/8/8/PPPPP3/4K3 w - - 0 1", 0.5, 2.0 },
		{ "Rook beats a knight", "4k3/8/8/8/8/8/2n5/R3K3 w - - 0 1", 1.0, 4.0 },
	};
	Table checks{ "Expectations (white's view, pawns)", { "Case", "Expected", "Score" }, {}, {} };
	int wrong = 0;
	for (const Expectation& e : expectations) {
		const Position pos = boardFromFen(e.fen).getPosition();
		const EvalValue stm = evaluator.overallScore(pos);
		const double white = pos.side_to_move == WHITE ? stm : -stm;
		const bool ok = std::isfinite(white) && white >= e.min && white <= e.max;
		if (!ok) ++wrong;
		checks.rows.push_back({ e.name, formatFixed(e.min, 2) + " … " + formatFixed(e.max, 2), formatFixed(white, 2) });
		checks.rowStatus.push_back(ok ? Status::PASS : Status::FAIL);
	}
	result.blocks.push_back(checks);

	Table scores{ "Library positions (white's view, pawns)", { "Position", "Score", "Side to move" }, {}, {} };
	for (const TestPosition& position : getTestPositions()) {
		const Position pos = boardFromFen(position.fen).getPosition();
		const EvalValue stm = evaluator.overallScore(pos);
		const double white = pos.side_to_move == WHITE ? stm : -stm;
		scores.rows.push_back({ std::string(position.name), (white > 0 ? "+" : "") + formatFixed(white, 2), pos.side_to_move == WHITE ? "white" : "black" });
		scores.rowStatus.push_back(Status::INFO);
	}
	result.blocks.push_back(scores);
	result.status = wrong ? Status::WARN : Status::PASS;
	result.summary = wrong ? std::to_string(wrong) + " of " + std::to_string(expectations.size()) + " expectations missed" : "all " + std::to_string(expectations.size()) + " expectations met";
	return result;
}

//the search uses collectAllRawValues, everything else the component functions: both must agree
CheckResult checkAllRawValues(Context& context) {
	CheckResult result;
	context.report("sampling positions");
	std::vector<Position> positions = randomPositions(60, 160, 4711);
	for (const TestPosition& position : getTestPositions()) positions.push_back(boardFromFen(position.fen).getPosition());

	Table table{ "Different values (first 8)", { "Position", "ComponentId", "Value", "Component function", "Shared" }, {}, {} };
	int wrong = 0;
	for (const Position& pos : positions) {
		if (context.cancelled()) break;
		AllRawValues shared;
		collectAllRawValues(pos, shared);
		for (std::size_t id = 0; id < COMPONENTS.size(); ++id) {
			const RawValues single = COMPONENTS[id].gatherRawValues(EvalContext{ pos });
			const auto report = [&](const std::string& value, int expected, int found) {
				++wrong;
				if (table.rows.size() >= 8) return;
				table.rows.push_back({ fen::build(pos), std::to_string(id), value, std::to_string(expected), std::to_string(found) });
				table.rowStatus.push_back(Status::FAIL);
			};
			if (single.count != RAW_VALUE_COUNTS[id]) {
				report("number of values", static_cast<int>(single.count), RAW_VALUE_COUNTS[id]);
				continue;
			}
			for (std::size_t i = 0; i < single.count; ++i) {
				const int own = shared.get(pos.side_to_move, COMPONENTS[id].id, i), enemy = shared.get(!pos.side_to_move, COMPONENTS[id].id, i);
				if (own != single.own[i]) report("own " + std::to_string(i), single.own[i], own);
				if (enemy != single.enemy[i]) report("enemy " + std::to_string(i), single.enemy[i], enemy);
			}
		}
	}
	result.status = wrong ? Status::FAIL : Status::PASS;
	result.summary = wrong ? std::to_string(wrong) + " raw values differ: a component changed in only one of the two places"
		: "all raw values of " + std::to_string(positions.size()) + " positions are the same as from the component functions";
	if (!table.rows.empty()) result.blocks.push_back(table);
	return result;
}

CheckResult checkPrinciples(Context& context) {
	CheckResult result;
	context.report("sampling positions");
	std::vector<Position> positions = randomPositions(20, 60, 2024);
	for (const TestPosition& position : getTestPositions()) positions.push_back(boardFromFen(position.fen).getPosition());

	struct Row { std::string title; double ns = 0; float low = std::numeric_limits<float>::max(), high = std::numeric_limits<float>::lowest(); bool broken = false; };
	std::vector<Row> rows;
	int varying = 0, broken = 0;
	double totalNs = 0, componentNs = 0;
	for (const PrincipleInfo& principle : PRINCIPLES) rows.push_back(Row{ std::string(principle.title) });
	for (std::size_t i = 0; i < positions.size() && !context.cancelled(); ++i) {
		//the components are calculated once per position, every principle is only a sum of them
		const EvalContext evalContext{ positions[i] };
		const ComponentResults components = evaluateAllScores(evalContext);
		const bool timed = i >= positions.size() - getTestPositions().size();	//timing on a handful of positions is enough
		if (timed) componentNs += nanosecondsPerCall([&] { sink(static_cast<std::uint64_t>(evaluateAllScores(evalContext)[ComponentId::CENTER_CONTROL].score)); }, 2);
		for (std::size_t p = 0; p < PRINCIPLES.size(); ++p) {
			Row& row = rows[p];
			const float value = PRINCIPLES[p].evaluate(components).score;
			if (!std::isfinite(value) || value < -100.0f || value > 100.0f) row.broken = true;
			row.low = std::min(row.low, value);
			row.high = std::max(row.high, value);
			if (timed) row.ns += nanosecondsPerCall([&] { sink(static_cast<std::uint64_t>(PRINCIPLES[p].evaluate(components).score * 1000)); }, 2);
		}
	}
	componentNs /= static_cast<double>(getTestPositions().size());
	totalNs = componentNs;
	for (Row& row : rows) {
		row.ns /= static_cast<double>(getTestPositions().size());
		totalNs += row.ns;
		if (row.low != row.high) ++varying;
		if (row.broken) ++broken;
	}

	BarChart chart{ "Cost per principle", "implemented principles · log scale", true, true, {}, ValueKind::NANOSECONDS };
	Table table{ "Implemented principles", { "Principle", "Range seen", "Cost" }, {}, {} };
	std::string stubs;
	int stubCount = 0;
	for (const Row& row : rows) {
		const bool varies = row.low != row.high;
		if (varies)
			chart.rows.push_back({ row.title, "", row.ns, formatNs(row.ns), "eval.principle." + slug(row.title) + ".ns", Tone::GREY });
		if (!varies && !row.broken) {	//stubs: one line instead of a table row each
			stubs += (stubs.empty() ? "" : ", ") + row.title + " (" + formatFixed(row.low, 2) + ")";
			++stubCount;
			continue;
		}
		table.rows.push_back({ row.title, row.broken ? "out of range / NaN" : (varies ? formatFixed(row.low, 2) + " … " + formatFixed(row.high, 2) : "constant " + formatFixed(row.low, 2)), formatNs(row.ns) });
		table.rowStatus.push_back(row.broken ? Status::FAIL : (varies ? Status::PASS : Status::SKIPPED));
	}
	if (!chart.rows.empty()) result.blocks.push_back(chart);
	if (!table.rows.empty()) result.blocks.push_back(table);
	if (stubCount) result.blocks.push_back(Note{ std::to_string(stubCount) + " stubs (same value everywhere): " + stubs });
	result.metrics.push_back({ "eval.principles.implemented", "Principles with varying output", static_cast<double>(varying), "", false });
	result.metrics.push_back({ "eval.principles.ns.total", "All principles, one position", totalNs, "ns", true });
	result.status = broken ? Status::FAIL : Status::INFO;
	result.summary = std::to_string(varying) + " of " + std::to_string(rows.size()) + " principles give varying output; together with the components they need they cost " + formatNs(totalNs) + " per position"
		+ (broken ? ", " + std::to_string(broken) + " out of [-100, 100] or NaN" : "");
	return result;
}

} // !namespace flightschool
