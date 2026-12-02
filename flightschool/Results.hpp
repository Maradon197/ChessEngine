#ifndef INCLUDED__FLIGHT_SCHOOL__RESULTS_HPP
#define INCLUDED__FLIGHT_SCHOOL__RESULTS_HPP

#include <optional>
#include <string>
#include <variant>
#include <vector>

//What a check produces. The checks only fill these in, Report.cpp decides how they look
//(HTML with charts, Markdown with tables)

namespace flightschool {

enum class Status { PASS, WARN, FAIL, INFO, SKIPPED };

//palette slots, the report maps them to colors
enum class Tone { BLUE, LIGHT_BLUE, RED, GREEN, DARK_GREEN, GREY, LIGHT_GREY, ORANGE, PURPLE };

//a number that is remembered between runs, so the next report can show "was ..."
struct Metric {
	std::string id;			//stable, e.g. "movegen.perft.kiwipete.nps"
	std::string label;
	double value = 0;
	std::string unit;		//"ms", "ns", "nodes/s", "%", ...
	bool lowerIsBetter = true;
};

//horizontal bars, one per row; the previous run's value is drawn as a tick
struct BarRow {
	std::string label;
	std::string sublabel;	//small grey text under the label
	double value = 0;
	std::string display;	//text right of the bar, e.g. "12.3 ms"; empty = the number
	std::string metricId;	//to look up the previous value, empty = no tick
	Tone tone = Tone::BLUE;
};
//how values of a bar chart are written (for the "was ..." text)
enum class ValueKind { COUNT, NANOSECONDS, MILLISECONDS, PERCENT, PER_SECOND, DECIMAL };

struct BarChart {
	std::string title;
	std::string subtitle;
	bool logScale = false;
	bool lowerIsBetter = true;	//colors the "was" delta
	std::vector<BarRow> rows;
	ValueKind kind = ValueKind::COUNT;
};

//one bar split into parts, e.g. where the search time goes
struct StackSegment { std::string label; double value = 0; Tone tone = Tone::BLUE; };
struct StackRow { std::string label; std::string sublabel; std::string rightText; std::vector<StackSegment> segments; };
struct StackChart {
	std::string title;
	std::string subtitle;
	std::vector<StackRow> rows;
};

struct LineSeries {
	std::string name;
	std::vector<std::pair<double, double>> points;	//x, y
	Tone tone = Tone::BLUE;
	bool dashed = false;
};
struct LineChart {
	std::string title;
	std::string subtitle;
	std::string xLabel;
	std::string yUnit;	//"ms", "nodes", ... for the axis labels
	bool logY = true;
	std::vector<LineSeries> series;
};

//vertical columns, one group per category (e.g. a depth), one column per series inside a group
struct ColumnSeries {
	std::string name;
	std::vector<double> values;	//one per category, NaN = no column (not reached)
	Tone tone = Tone::BLUE;
};
struct ColumnChart {
	std::string title;
	std::string subtitle;
	std::string xLabel;
	std::string yUnit;	//"ms", "nodes", ...
	bool logY = true;
	std::vector<std::string> categories;	//the labels under the groups, "1", "2", ...
	std::vector<ColumnSeries> series;
};

struct Table {
	std::string title;
	std::vector<std::string> header;
	std::vector<std::vector<std::string>> rows;
	std::vector<Status> rowStatus;	//optional, one per row: tints the row
};

struct Note { std::string text; };	//plain data text, e.g. a list of names

//one line with a few numbers, e.g. "✓ all 26 perft counts match · 26.05M leaf nodes/s"
//consecutive headlines of one category are drawn in the same line
struct Figure {
	std::string label;		//"Evaluation", may be empty
	double value = 0;
	std::string display;	//"17%"
	std::string metricId;	//for "was ...", empty = none
	ValueKind kind = ValueKind::COUNT;
	bool lowerIsBetter = true;
};
struct Headline {
	Status status = Status::INFO;	//PASS / FAIL get a ✓ / ✗ in front
	std::string text;
	std::vector<Figure> figures;
};

using Block = std::variant<BarChart, StackChart, LineChart, ColumnChart, Table, Note, Headline>;

struct CheckResult {
	std::string id;
	std::string category;
	std::string title;
	Status status = Status::INFO;
	std::string summary;	//one line, shown next to the status
	std::vector<Block> blocks;
	std::vector<Block> quickBlocks;	//what the quick report shows of this check (only checks in the quick set fill it)
	std::vector<Metric> metrics;
	double seconds = 0;		//how long the check took
};

struct RunInfo {
	std::string startedAt;	//local time, "2026-11-29 18:30:12"
	std::string fileStamp;	//"2026-11-29_18-30-12"
	std::string buildType;	//"Release" / "Debug (timings are not meaningful)"
	std::string compiler;
	std::string engine;		//"Rhea 0.3.0", the version under test
	long long searchTimeCapMs = 0;
	int maxSearchDepth = 0;
	int quiescenceDepth = 0;
	double totalSeconds = 0;
	bool cancelled = false;
	std::string previousRun;	//stamp of the run the ticks come from (with its engine version if known), empty = none
	bool quick = false;			//the quick report
};

std::string statusName(Status status);

} // !namespace flightschool

#endif
