#include "Report.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

#include "Internal.hpp"

namespace fs = std::filesystem;

namespace flightschool {

namespace {

using PreviousValues = std::map<std::string, double>;

constexpr const char* ENGINE_LINE = "# engine\t";	//the metrics file's second line names the version that ran

//---------------------------------------------------------------- history

std::string loadPrevious(const fs::path& historyFolder, const std::string& currentStamp, PreviousValues& values) {
	std::error_code error;
	if (!fs::is_directory(historyFolder, error)) return "";
	std::string latest;
	for (const fs::directory_entry& file : fs::directory_iterator(historyFolder, error)) {
		if (file.path().extension() != ".tsv") continue;
		const std::string stamp = file.path().stem().string();
		if (stamp < currentStamp && stamp > latest) latest = stamp;
	}
	if (latest.empty()) return "";
	std::ifstream in(historyFolder / (latest + ".tsv"));
	std::string line;
	std::string engine;	//runs from before versions were written down have none
	while (std::getline(in, line)) {
		if (line.rfind(ENGINE_LINE, 0) == 0) engine = line.substr(std::string(ENGINE_LINE).size());
		const std::size_t tab = line.find('\t');
		if (tab == std::string::npos || line[0] == '#') continue;
		try { values[line.substr(0, tab)] = std::stod(line.substr(tab + 1)); } catch (...) {}
	}
	return engine.empty() ? latest : latest + " (" + engine + ")";
}

void saveMetrics(const fs::path& file, const RunOutput& output) {
	std::ofstream out(file);
	out << "# Flight School metrics, " << output.info.startedAt << ", " << output.info.buildType << "\n";
	out << ENGINE_LINE << output.info.engine << "\n";
	out.precision(10);
	for (const CheckResult& result : output.results)
		for (const Metric& metric : result.metrics)
			out << metric.id << '\t' << metric.value << '\t' << metric.unit << '\t' << metric.label << '\n';
}

//---------------------------------------------------------------- shared helpers

std::string escape(const std::string& text) {
	std::string out;
	out.reserve(text.size());
	for (char c : text) {
		switch (c) {
		case '&': out += "&amp;"; break;
		case '<': out += "&lt;"; break;
		case '>': out += "&gt;"; break;
		case '"': out += "&quot;"; break;
		default: out += c;
		}
	}
	return out;
}

std::string toneColor(Tone tone) {
	switch (tone) {
	case Tone::BLUE: return "var(--blue)";
	case Tone::LIGHT_BLUE: return "var(--lightblue)";
	case Tone::RED: return "var(--red)";
	case Tone::GREEN: return "var(--green)";
	case Tone::DARK_GREEN: return "var(--darkgreen)";
	case Tone::GREY: return "var(--grey)";
	case Tone::LIGHT_GREY: return "var(--lightgrey)";
	case Tone::ORANGE: return "var(--orange)";
	case Tone::PURPLE: return "var(--purple)";
	}
	return "var(--blue)";
}

std::string statusClass(Status status) {
	switch (status) {
	case Status::PASS: return "pass";
	case Status::WARN: return "warn";
	case Status::FAIL: return "fail";
	case Status::INFO: return "info";
	case Status::SKIPPED: return "skip";
	}
	return "info";
}

std::string formatKind(double value, ValueKind kind) {
	switch (kind) {
	case ValueKind::NANOSECONDS: return formatNs(value);
	case ValueKind::MILLISECONDS: return formatTime(value);
	case ValueKind::PERCENT: return formatFixed(value, 1) + "%";
	case ValueKind::PER_SECOND: return formatCount(value) + "/s";
	case ValueKind::DECIMAL: return formatFixed(value, 2);
	case ValueKind::COUNT: break;
	}
	return formatCount(value);
}

//---------------------------------------------------------------- HTML

const char* CSS = R"CSS(
:root{--bg:#1a1a19;--panel:#222220;--track:#2c2c2a;--text:#e9e7e2;--muted:#9a9893;--faint:#6d6b66;--line:#34332f;
--blue:#3b78e7;--lightblue:#8db8f0;--red:#e5534b;--green:#20a07a;--darkgreen:#0f5e48;--grey:#8b8a86;--lightgrey:#d4d2cb;--orange:#e07a3f;--purple:#9b7fd4;
--pass:#20a07a;--warn:#e0a33f;--fail:#e5534b;--info:#5b8fd9;--skip:#6d6b66}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--text);font:14px/1.45 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
main{max-width:980px;margin:0 auto;padding:36px 28px 80px}
h1{font-size:26px;margin:0 0 4px;letter-spacing:-.01em} h1 span{color:var(--muted);font-weight:400}
h2{font-size:18px;margin:44px 0 6px;padding-bottom:8px;border-bottom:1px solid var(--line)}
h3{font-size:15px;margin:0}
.meta{color:var(--muted);font-size:13px}
.banner{margin:16px 0;padding:10px 14px;border-radius:8px;background:#3a2a12;color:#f1c27d;font-size:13px}
.cards{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:10px;margin:22px 0}
.card{background:var(--panel);border-radius:10px;padding:12px 14px;text-decoration:none;color:inherit;border:1px solid transparent}
.card:hover{border-color:var(--line)}
.card .name{font-weight:600;font-size:13px} .card .counts{margin-top:8px;display:flex;gap:6px;flex-wrap:wrap}
.pill{display:inline-block;font-size:10.5px;font-weight:700;letter-spacing:.04em;padding:2px 7px;border-radius:999px;color:#111}
.pill.pass{background:var(--pass)}.pill.warn{background:var(--warn)}.pill.fail{background:var(--fail)}.pill.info{background:var(--info)}.pill.skip{background:var(--skip);color:#ddd}
.overview{width:100%;border-collapse:collapse;margin-top:4px}
.overview td{padding:6px 8px;border-bottom:1px solid var(--line);vertical-align:top}
.overview td:first-child{width:74px} .overview a{color:var(--text);text-decoration:none;font-weight:600} .overview a:hover{text-decoration:underline}
.overview .t{color:var(--faint);text-align:right;white-space:nowrap;font-variant-numeric:tabular-nums}
.check{background:var(--panel);border-radius:12px;padding:18px 20px;margin:14px 0}
.check-head{display:flex;align-items:center;gap:10px}
.check-head .t{margin-left:auto;color:var(--faint);font-size:12px}
.summary{color:var(--muted);margin:6px 0 4px}
.block{margin-top:20px}
.btitle{font-weight:600;font-size:14px} .bsub{color:var(--muted);font-size:12px;margin-bottom:10px}
.bars{display:grid;grid-template-columns:minmax(120px,190px) 1fr 96px;column-gap:14px;row-gap:9px;align-items:center}
.bl{font-size:13px} .bl small{display:block;color:var(--faint);font-size:11px;line-height:1.2}
.track{position:relative;height:16px;background:var(--track);border-radius:3px}
.fill{position:absolute;left:0;top:0;bottom:0;border-radius:3px}
.tick{position:absolute;top:-3px;bottom:-3px;width:2px;background:#f2f0ea;border-radius:1px;opacity:.85}
.bv{text-align:right;font-variant-numeric:tabular-nums;font-size:13px} .bv small{display:block;font-size:11px;color:var(--faint)}
.better{color:var(--pass)!important}.worse{color:var(--fail)!important}
.stack-row{display:grid;grid-template-columns:1fr auto;margin-bottom:4px;font-size:13px}
.stack-row small{color:var(--faint);font-size:11px;margin-left:6px}
.stack{display:flex;height:18px;border-radius:3px;overflow:hidden;margin-bottom:12px;background:var(--track)}
.stack div{height:100%}
.legend{display:flex;gap:14px;flex-wrap:wrap;font-size:12px;color:var(--muted);margin-top:4px}
.legend i{display:inline-block;width:10px;height:10px;border-radius:2px;margin-right:5px;vertical-align:-1px}
table.data{width:100%;border-collapse:collapse;font-size:12.5px;font-variant-numeric:tabular-nums}
table.data th{text-align:left;color:var(--muted);font-weight:500;padding:5px 8px;border-bottom:1px solid var(--line)}
table.data td{padding:5px 8px;border-bottom:1px solid #2a2927;word-break:break-word}
table.data tr td:first-child{border-left:3px solid transparent}
table.data tr.pass td:first-child{border-left-color:var(--pass)}table.data tr.warn td:first-child{border-left-color:var(--warn)}
table.data tr.fail td:first-child{border-left-color:var(--fail)}table.data tr.skip td{color:var(--faint)}
.note{font-size:12.5px}
.headline{font-size:15px;display:flex;flex-wrap:wrap;gap:4px 18px;align-items:baseline}
.headline b{font-size:17px}
.headline .mark{font-weight:700;font-size:17px}.mark.pass{color:var(--pass)}.mark.fail{color:var(--fail)}
.headline small{color:var(--faint);font-size:11px;margin-left:4px}
.headline .fig{white-space:nowrap}
svg text{fill:var(--muted);font-size:11px} svg .grid{stroke:#2e2d2a} svg .axis{stroke:#45443f}
footer{margin-top:50px;color:var(--faint);font-size:12px}
)CSS";

std::string deltaHtml(double now, double was, bool lowerIsBetter, ValueKind kind) {
	if (was == 0 && now == 0) return "";
	const double change = was != 0 ? (now - was) / std::abs(was) : 0;
	std::string cls;
	//timings jitter a few percent between runs; shares of a whole move in percentage points instead
	const bool significant = kind == ValueKind::PERCENT ? std::abs(now - was) >= 3.0 : std::abs(change) >= 0.10;
	if (significant) cls = ((now < was) == lowerIsBetter) ? "better" : "worse";
	return "<small class=\"" + cls + "\">was " + escape(formatKind(was, kind)) + "</small>";
}

void renderBars(std::ostringstream& out, const BarChart& chart, const PreviousValues& previous) {
	double high = 0, low = 1e300;
	for (const BarRow& row : chart.rows) {
		high = std::max(high, row.value);
		if (row.value > 0) low = std::min(low, row.value);
		const auto it = row.metricId.empty() ? previous.end() : previous.find(row.metricId);
		if (it != previous.end()) { high = std::max(high, it->second); if (it->second > 0) low = std::min(low, it->second); }
	}
	if (high <= 0) high = 1;
	if (low > high) low = high;
	const double logLow = std::log10(low) - 0.35, logHigh = std::log10(high) + 0.05;
	const auto position = [&](double value) {
		double f = chart.logScale ? (value > 0 ? (std::log10(value) - logLow) / std::max(1e-9, logHigh - logLow) : 0) : value / (high * 1.02);
		return std::clamp(f, 0.0, 1.0) * 100;
	};
	out << "<div class=\"bars\">";
	for (const BarRow& row : chart.rows) {
		out << "<div class=\"bl\">" << escape(row.label);
		if (!row.sublabel.empty()) out << "<small>" << escape(row.sublabel) << "</small>";
		out << "</div><div class=\"track\"><div class=\"fill\" style=\"width:" << formatFixed(position(row.value), 2) << "%;background:" << toneColor(row.tone) << "\"></div>";
		const auto it = row.metricId.empty() ? previous.end() : previous.find(row.metricId);
		if (it != previous.end()) out << "<div class=\"tick\" title=\"previous run\" style=\"left:calc(" << formatFixed(position(it->second), 2) << "% - 1px)\"></div>";
		out << "</div><div class=\"bv\">" << escape(row.display.empty() ? formatCount(row.value) : row.display);
		if (it != previous.end()) out << deltaHtml(row.value, it->second, chart.lowerIsBetter, chart.kind);
		out << "</div>";
	}
	out << "</div>";
}

void renderStack(std::ostringstream& out, const StackChart& chart) {
	std::vector<std::pair<std::string, Tone>> legend;
	for (const StackRow& row : chart.rows) {
		double total = 0;
		for (const StackSegment& segment : row.segments) total += segment.value;
		out << "<div class=\"stack-row\"><div>" << escape(row.label) << "<small>" << escape(row.sublabel) << "</small></div><div class=\"meta\">" << escape(row.rightText) << "</div></div>";
		out << "<div class=\"stack\">";
		for (const StackSegment& segment : row.segments) {
			const double share = total > 0 ? segment.value / total : 0;
			out << "<div title=\"" << escape(segment.label) << ": " << formatPercent(share) << "\" style=\"width:" << formatFixed(share * 100, 3) << "%;background:" << toneColor(segment.tone) << "\"></div>";
			if (std::none_of(legend.begin(), legend.end(), [&](const auto& l) { return l.first == segment.label; })) legend.push_back({ segment.label, segment.tone });
		}
		out << "</div>";
	}
	out << "<div class=\"legend\">";
	for (const auto& [label, tone] : legend) out << "<span><i style=\"background:" << toneColor(tone) << "\"></i>" << escape(label) << "</span>";
	out << "</div>";
}

std::string axisLabel(double value, const std::string& unit) {
	if (unit == "ms") return formatTime(value);
	if (unit.empty()) return formatFixed(value, value < 10 ? 1 : 0);
	return formatCount(value);
}

void renderLine(std::ostringstream& out, const LineChart& chart) {
	double xMin = 1e300, xMax = -1e300, yMin = 1e300, yMax = -1e300;
	for (const LineSeries& series : chart.series)
		for (const auto& [x, y] : series.points) {
			xMin = std::min(xMin, x); xMax = std::max(xMax, x);
			if (!chart.logY || y > 0) { yMin = std::min(yMin, y); yMax = std::max(yMax, y); }
		}
	if (xMin > xMax) { out << "<div class=\"note\">no data</div>"; return; }
	if (xMax == xMin) { xMin -= 1; xMax += 1; }
	const int W = 900, H = 300, L = 64, R = 16, T = 12, B = 34;
	double y0, y1;
	int linearSteps = 4;
	if (chart.logY) { y0 = std::floor(std::log10(yMin)); y1 = std::ceil(std::log10(yMax)); if (y1 == y0) y1 += 1; }
	else {	//the lowest top made of 4 to 6 nice steps (1, 2, 2.5, 5 × 10^k each)
		y0 = 0;
		y1 = 0;
		for (int steps = 4; steps <= 6; ++steps) {
			const double raw = std::max(yMax, 1e-9) / steps;
			const double magnitude = std::pow(10.0, std::floor(std::log10(raw)));
			for (double nice : { 1.0, 2.0, 2.5, 5.0, 10.0 })
				if (nice * magnitude >= raw) {
					if (y1 == 0 || nice * magnitude * steps < y1) { y1 = nice * magnitude * steps; linearSteps = steps; }
					break;
				}
		}
	}
	const auto px = [&](double x) { return L + (x - xMin) / (xMax - xMin) * (W - L - R); };
	const auto py = [&](double y) { const double v = chart.logY ? std::log10(std::max(y, 1e-12)) : y; return T + (1 - (v - y0) / (y1 - y0)) * (H - T - B); };
	out << "<svg viewBox=\"0 0 " << W << ' ' << H << "\" width=\"100%\" role=\"img\">";
	//grid
	if (chart.logY) {
		for (int e = static_cast<int>(y0); e <= static_cast<int>(y1); ++e) {
			const double value = std::pow(10.0, e);
			out << "<line class=\"grid\" x1=\"" << L << "\" x2=\"" << W - R << "\" y1=\"" << py(value) << "\" y2=\"" << py(value) << "\"/>";
			out << "<text x=\"" << L - 8 << "\" y=\"" << py(value) + 4 << "\" text-anchor=\"end\">" << escape(axisLabel(value, chart.yUnit)) << "</text>";
		}
	} else {
		for (int i = 0; i <= linearSteps; ++i) {
			const double value = y1 * i / linearSteps;
			out << "<line class=\"grid\" x1=\"" << L << "\" x2=\"" << W - R << "\" y1=\"" << py(value) << "\" y2=\"" << py(value) << "\"/>";
			out << "<text x=\"" << L - 8 << "\" y=\"" << py(value) + 4 << "\" text-anchor=\"end\">" << escape(axisLabel(value, chart.yUnit)) << "</text>";
		}
	}
	for (int x = static_cast<int>(std::ceil(xMin)); x <= static_cast<int>(xMax); ++x)
		out << "<text x=\"" << px(x) << "\" y=\"" << H - B + 18 << "\" text-anchor=\"middle\">" << x << "</text>";
	out << "<text x=\"" << (L + W - R) / 2 << "\" y=\"" << H - 2 << "\" text-anchor=\"middle\">" << escape(chart.xLabel) << "</text>";
	//series
	for (const LineSeries& series : chart.series) {
		if (series.points.empty()) continue;
		const std::string color = toneColor(series.tone);
		out << "<polyline fill=\"none\" stroke=\"" << color << "\" stroke-width=\"2\"" << (series.dashed ? " stroke-dasharray=\"5 4\" opacity=\".75\"" : "") << " points=\"";
		for (const auto& [x, y] : series.points) out << formatFixed(px(x), 1) << ',' << formatFixed(py(y), 1) << ' ';
		out << "\"/>";
		for (const auto& [x, y] : series.points)
			out << "<circle cx=\"" << formatFixed(px(x), 1) << "\" cy=\"" << formatFixed(py(y), 1) << "\" r=\"" << (series.dashed ? 2.5 : 3.5) << "\" fill=\"" << color
				<< "\"><title>" << escape(series.name) << ", " << escape(chart.xLabel) << ' ' << x << ": " << escape(axisLabel(y, chart.yUnit)) << "</title></circle>";
	}
	out << "</svg><div class=\"legend\">";
	for (const LineSeries& series : chart.series) {
		if (series.dashed) continue;
		out << "<span><i style=\"background:" << toneColor(series.tone) << "\"></i>" << escape(series.name) << "</span>";
	}
	out << "</div>";
}

void renderColumns(std::ostringstream& out, const ColumnChart& chart) {
	double yMin = 1e300, yMax = -1e300;
	for (const ColumnSeries& series : chart.series)
		for (double v : series.values)
			if (std::isfinite(v) && (!chart.logY || v > 0)) { yMin = std::min(yMin, v); yMax = std::max(yMax, v); }
	if (chart.categories.empty() || yMin > yMax) { out << "<div class=\"note\">no data</div>"; return; }
	const int W = 900, H = 300, L = 64, R = 16, T = 12, B = 34;
	double y0 = 0, y1 = 0;
	int linearSteps = 4;
	if (chart.logY) {
		y0 = std::floor(std::log10(yMin));
		y1 = std::ceil(std::log10(yMax));
		if (y1 == y0) y1 += 1;
	} else {
		for (int steps = 4; steps <= 6; ++steps) {
			const double raw = std::max(yMax, 1e-9) / steps;
			const double magnitude = std::pow(10.0, std::floor(std::log10(raw)));
			for (double nice : { 1.0, 2.0, 2.5, 5.0, 10.0 })
				if (nice * magnitude >= raw) {
					if (y1 == 0 || nice * magnitude * steps < y1) { y1 = nice * magnitude * steps; linearSteps = steps; }
					break;
				}
		}
	}
	const double bottom = H - B;
	//on a log scale the columns grow from the lowest grid line, so the smallest value is still a sliver
	const auto py = [&](double y) { const double v = chart.logY ? std::log10(std::max(y, 1e-12)) : y; return T + (1 - (v - y0) / (y1 - y0)) * (bottom - T); };
	out << "<svg viewBox=\"0 0 " << W << ' ' << H << "\" width=\"100%\" role=\"img\">";
	if (chart.logY) {
		for (int e = static_cast<int>(y0); e <= static_cast<int>(y1); ++e) {
			const double value = std::pow(10.0, e);
			out << "<line class=\"grid\" x1=\"" << L << "\" x2=\"" << W - R << "\" y1=\"" << py(value) << "\" y2=\"" << py(value) << "\"/>";
			out << "<text x=\"" << L - 8 << "\" y=\"" << py(value) + 4 << "\" text-anchor=\"end\">" << escape(axisLabel(value, chart.yUnit)) << "</text>";
		}
	} else {
		for (int i = 0; i <= linearSteps; ++i) {
			const double value = y1 * i / linearSteps;
			out << "<line class=\"grid\" x1=\"" << L << "\" x2=\"" << W - R << "\" y1=\"" << py(value) << "\" y2=\"" << py(value) << "\"/>";
			out << "<text x=\"" << L - 8 << "\" y=\"" << py(value) + 4 << "\" text-anchor=\"end\">" << escape(axisLabel(value, chart.yUnit)) << "</text>";
		}
	}
	const double groupWidth = static_cast<double>(W - L - R) / static_cast<double>(chart.categories.size());
	const double inner = groupWidth * 0.8;
	const double columnWidth = inner / static_cast<double>(std::max<std::size_t>(chart.series.size(), 1));
	for (std::size_t c = 0; c < chart.categories.size(); ++c) {
		const double groupLeft = L + groupWidth * static_cast<double>(c) + (groupWidth - inner) / 2;
		for (std::size_t s = 0; s < chart.series.size(); ++s) {
			const ColumnSeries& series = chart.series[s];
			if (c >= series.values.size() || !std::isfinite(series.values[c])) continue;
			const double value = series.values[c];
			const double top = std::min(py(value), bottom - 1.0);	//at least a hairline
			out << "<rect x=\"" << formatFixed(groupLeft + columnWidth * static_cast<double>(s) + 0.5, 1) << "\" y=\"" << formatFixed(top, 1)
				<< "\" width=\"" << formatFixed(std::max(columnWidth - 1.0, 1.0), 1) << "\" height=\"" << formatFixed(bottom - top, 1)
				<< "\" rx=\"1.5\" fill=\"" << toneColor(series.tone) << "\"><title>" << escape(series.name) << ", " << escape(chart.xLabel) << ' '
				<< escape(chart.categories[c]) << ": " << escape(axisLabel(value, chart.yUnit)) << "</title></rect>";
		}
		out << "<text x=\"" << formatFixed(L + groupWidth * (static_cast<double>(c) + 0.5), 1) << "\" y=\"" << bottom + 18 << "\" text-anchor=\"middle\">"
			<< escape(chart.categories[c]) << "</text>";
	}
	out << "<text x=\"" << (L + W - R) / 2 << "\" y=\"" << H - 2 << "\" text-anchor=\"middle\">" << escape(chart.xLabel) << "</text>";
	out << "</svg><div class=\"legend\">";
	for (const ColumnSeries& series : chart.series)
		out << "<span><i style=\"background:" << toneColor(series.tone) << "\"></i>" << escape(series.name) << "</span>";
	out << "</div>";
}

void renderTable(std::ostringstream& out, const Table& table) {
	out << "<table class=\"data\"><tr>";
	for (const std::string& head : table.header) out << "<th>" << escape(head) << "</th>";
	out << "</tr>";
	for (std::size_t i = 0; i < table.rows.size(); ++i) {
		const std::string cls = i < table.rowStatus.size() ? statusClass(table.rowStatus[i]) : "";
		out << "<tr class=\"" << cls << "\">";
		for (const std::string& cell : table.rows[i]) out << "<td>" << escape(cell) << "</td>";
		out << "</tr>";
	}
	out << "</table>";
}

void renderHeadlines(std::ostringstream& out, const std::vector<const Headline*>& lines, const PreviousValues& previous) {
	out << "<div class=\"headline\">";
	for (const Headline* line : lines) {
		const bool marked = line->status == Status::PASS || line->status == Status::FAIL;
		if (marked || !line->text.empty()) {
			out << "<span class=\"fig\">";
			if (marked) out << "<span class=\"mark " << statusClass(line->status) << "\">" << (line->status == Status::PASS ? "✓" : "✗") << "</span> ";
			out << escape(line->text) << "</span>";
		}
		for (const Figure& figure : line->figures) {
			out << "<span class=\"fig\">";
			if (!figure.label.empty()) out << escape(figure.label) << " ";
			out << (figure.label.empty() && figure.metricId.empty() ? "<span>" : "<b>") << escape(figure.display) << (figure.label.empty() && figure.metricId.empty() ? "</span>" : "</b>");
			const auto it = figure.metricId.empty() ? previous.end() : previous.find(figure.metricId);
			if (it != previous.end()) out << deltaHtml(figure.value, it->second, figure.lowerIsBetter, figure.kind);
			out << "</span>";
		}
	}
	out << "</div>";
}

//blocks of one check; consecutive headlines share a line
void renderBlocks(std::ostringstream& out, const std::vector<Block>& blocks, const PreviousValues& previous) {
	std::vector<const Headline*> pending;
	const auto flush = [&] {
		if (pending.empty()) return;
		out << "<div class=\"block\">";
		renderHeadlines(out, pending, previous);
		out << "</div>";
		pending.clear();
	};
	for (const Block& block : blocks) {
		if (const Headline* line = std::get_if<Headline>(&block)) { pending.push_back(line); continue; }
		flush();
		out << "<div class=\"block\">";
		std::visit([&](const auto& b) {
			using T = std::decay_t<decltype(b)>;
			if constexpr (std::is_same_v<T, Note>) {
				out << "<div class=\"note\">" << escape(b.text) << "</div>";
			} else if constexpr (std::is_same_v<T, Headline>) {
			} else {
				if (!b.title.empty()) out << "<div class=\"btitle\">" << escape(b.title) << "</div>";
				if constexpr (!std::is_same_v<T, Table>) { if (!b.subtitle.empty()) out << "<div class=\"bsub\">" << escape(b.subtitle) << "</div>"; }
				else out << "<div style=\"height:8px\"></div>";
				if constexpr (std::is_same_v<T, BarChart>) renderBars(out, b, previous);
				else if constexpr (std::is_same_v<T, StackChart>) renderStack(out, b);
				else if constexpr (std::is_same_v<T, LineChart>) renderLine(out, b);
				else if constexpr (std::is_same_v<T, ColumnChart>) renderColumns(out, b);
				else if constexpr (std::is_same_v<T, Table>) renderTable(out, b);
			}
		}, block);
		out << "</div>";
	}
	flush();
}

std::string htmlHead(const std::string& title) {
	return "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
		"<title>" + escape(title) + "</title><style>" + std::string(CSS) + "</style></head><body><main>";
}

std::string settingsLine(const RunInfo& info) {
	return info.engine + " · " + info.startedAt + " · " + info.buildType + " · " + info.compiler + " · search cap " + formatTime(static_cast<double>(info.searchTimeCapMs))
		+ ", depth ≤ " + std::to_string(info.maxSearchDepth) + ", quiescence " + std::to_string(info.quiescenceDepth) + " · ran " + formatFixed(info.totalSeconds, 1) + " s";
}

std::string banners(const RunInfo& info) {
	std::string out;
	if (info.buildType.rfind("Debug", 0) == 0) out += "<div class=\"banner\">Debug build: timings are not meaningful.</div>";
	if (info.cancelled) out += "<div class=\"banner\">Cancelled: some checks are missing or incomplete.</div>";
	return out;
}

//the quick report: the chosen blocks of a few checks, no statuses, no comparison with earlier runs
std::string buildQuickHtml(const RunOutput& output) {
	const RunInfo& info = output.info;
	const PreviousValues none;
	std::ostringstream out;
	out << htmlHead("Quick Flight Report · " + info.engine + " · " + info.startedAt);
	out << "<h1>Quick Flight Report</h1><div class=\"meta\">" << escape(settingsLine(info)) << "</div>" << banners(info);
	//perft and perft speed share one panel and one line
	std::vector<Block> movegen;
	for (const CheckResult& r : output.results)
		if (r.category == "Move generation") movegen.insert(movegen.end(), r.quickBlocks.begin(), r.quickBlocks.end());
	const auto panel = [&](const std::string& title, const std::vector<Block>& blocks) {
		out << "<section class=\"check\"><div class=\"check-head\"><h3>" << escape(title) << "</h3></div>";
		renderBlocks(out, blocks, none);
		out << "</section>";
	};
	if (!movegen.empty()) panel("Move generation", movegen);
	for (const CheckResult& r : output.results)
		if (r.category != "Move generation" && !r.quickBlocks.empty()) panel(r.title, r.quickBlocks);
	out << "</main></body></html>\n";
	return out.str();
}

std::string anchor(const std::string& id) { return "c-" + slug(id); }

std::string buildHtml(const RunOutput& output, const PreviousValues& previous) {
	const RunInfo& info = output.info;
	std::ostringstream out;
	out << htmlHead("Flight Report · " + info.engine + " · " + info.startedAt);
	out << "<h1>Flight Report</h1><div class=\"meta\">" << escape(settingsLine(info)) << "</div>";
	out << "<div class=\"meta\">" << (info.previousRun.empty() ? std::string("No earlier run to compare with") : "Compared with " + escape(info.previousRun)) << "</div>";
	out << banners(info);

	//category cards
	out << "<div class=\"cards\">";
	for (const std::string& category : listCategories()) {
		int counts[5] = {};
		bool any = false;
		for (const CheckResult& r : output.results) if (r.category == category) { ++counts[static_cast<int>(r.status)]; any = true; }
		if (!any) continue;
		out << "<a class=\"card\" href=\"#" << anchor(category) << "\"><div class=\"name\">" << escape(category) << "</div><div class=\"counts\">";
		for (Status s : { Status::FAIL, Status::WARN, Status::PASS, Status::INFO, Status::SKIPPED })
			if (counts[static_cast<int>(s)]) out << "<span class=\"pill " << statusClass(s) << "\">" << counts[static_cast<int>(s)] << ' ' << statusName(s) << "</span>";
		out << "</div></a>";
	}
	out << "</div>";

	//overview
	out << "<table class=\"overview\">";
	for (const CheckResult& r : output.results)
		out << "<tr><td><span class=\"pill " << statusClass(r.status) << "\">" << statusName(r.status) << "</span></td><td><a href=\"#" << anchor(r.id) << "\">"
			<< escape(r.title) << "</a><div class=\"meta\">" << escape(r.summary) << "</div></td><td class=\"t\">" << escape(formatFixed(r.seconds, 1)) << " s</td></tr>";
	out << "</table>";

	//details per category
	std::string currentCategory;
	for (const CheckResult& r : output.results) {
		if (r.category != currentCategory) {
			currentCategory = r.category;
			out << "<h2 id=\"" << anchor(currentCategory) << "\">" << escape(currentCategory) << "</h2>";
		}
		out << "<section class=\"check\" id=\"" << anchor(r.id) << "\"><div class=\"check-head\"><span class=\"pill " << statusClass(r.status) << "\">"
			<< statusName(r.status) << "</span><h3>" << escape(r.title) << "</h3><span class=\"t\">" << escape(formatFixed(r.seconds, 1)) << " s</span></div>";
		out << "<div class=\"summary\">" << escape(r.summary) << "</div>";
		renderBlocks(out, r.blocks, previous);
		out << "</section>";
	}
	out << "<footer>Metrics: history/" << escape(info.fileStamp) << ".tsv</footer>";
	out << "</main></body></html>\n";
	return out.str();
}

//---------------------------------------------------------------- Markdown

std::string mdCell(std::string text) {
	std::string out;
	for (char c : text) { if (c == '|') out += "\\|"; else if (c != '\n') out += c; }
	return out;
}

void mdBlocks(std::ostringstream& out, const std::vector<Block>& blocks, const PreviousValues& previous) {
	std::string headline;
	const auto flush = [&] { if (!headline.empty()) { out << '\n' << headline << "\n"; headline.clear(); } };
	for (const Block& block : blocks) {
		if (const Headline* line = std::get_if<Headline>(&block)) {
			std::string text = line->status == Status::PASS ? "✓ " : (line->status == Status::FAIL ? "✗ " : "");
			text += line->text;
			for (const Figure& f : line->figures) {
				const bool plain = f.label.empty() && f.metricId.empty();	//context text, not a number
				text += (text.empty() || text.back() == ':' ? (text.empty() ? "" : " ") : " · ") + (f.label.empty() ? "" : f.label + " ") + (plain ? f.display : "**" + f.display + "**");
				const auto it = f.metricId.empty() ? previous.end() : previous.find(f.metricId);
				if (it != previous.end()) text += " (was " + formatKind(it->second, f.kind) + ")";
			}
			headline += (headline.empty() ? "" : " · ") + text;
			continue;
		}
		flush();
			out << '\n';
			std::visit([&](const auto& b) {
				using T = std::decay_t<decltype(b)>;
				if constexpr (std::is_same_v<T, Note>) {
					out << b.text << "\n";
				} else if constexpr (std::is_same_v<T, Headline>) {
				} else if constexpr (std::is_same_v<T, BarChart>) {
					out << "**" << b.title << "**" << (b.subtitle.empty() ? "" : " — " + b.subtitle) << "\n\n| | Value | Previous |\n|---|---:|---:|\n";
					for (const BarRow& row : b.rows) {
						const auto it = row.metricId.empty() ? previous.end() : previous.find(row.metricId);
						out << "| " << mdCell(row.label + (row.sublabel.empty() ? "" : " (" + row.sublabel + ")")) << " | " << mdCell(row.display.empty() ? formatCount(row.value) : row.display)
							<< " | " << (it == previous.end() ? "" : mdCell(formatKind(it->second, b.kind))) << " |\n";
					}
				} else if constexpr (std::is_same_v<T, StackChart>) {
					out << "**" << b.title << "** — " << b.subtitle << "\n\n|";
					if (!b.rows.empty()) {
						out << " |";
						for (const StackSegment& s : b.rows[0].segments) out << ' ' << mdCell(s.label) << " |";
						out << "\n|---|";
						for (std::size_t i = 0; i < b.rows[0].segments.size(); ++i) out << "---:|";
						out << '\n';
						for (const StackRow& row : b.rows) {
							double total = 0;
							for (const StackSegment& s : row.segments) total += s.value;
							out << "| " << mdCell(row.label + " " + row.sublabel) << " |";
							for (const StackSegment& s : row.segments) out << ' ' << formatPercent(total > 0 ? s.value / total : 0, 0) << " |";
							out << '\n';
						}
					}
				} else if constexpr (std::is_same_v<T, ColumnChart>) {
					out << "**" << b.title << "** — " << b.subtitle << "\n\n| " << b.xLabel << " |";
					for (const ColumnSeries& s : b.series) out << ' ' << mdCell(s.name) << " |";
					out << "\n|---|";
					for (std::size_t i = 0; i < b.series.size(); ++i) out << "---:|";
					out << '\n';
					for (std::size_t c = 0; c < b.categories.size(); ++c) {
						out << "| " << mdCell(b.categories[c]) << " |";
						for (const ColumnSeries& s : b.series)
							out << ' ' << (c < s.values.size() && std::isfinite(s.values[c]) ? axisLabel(s.values[c], b.yUnit) : "") << " |";
						out << '\n';
					}
				} else if constexpr (std::is_same_v<T, LineChart>) {
					out << "**" << b.title << "** — " << b.subtitle << "\n\n| " << b.xLabel << " |";
					std::vector<double> xs;
					for (const LineSeries& s : b.series) for (const auto& p : s.points) if (std::find(xs.begin(), xs.end(), p.first) == xs.end()) xs.push_back(p.first);
					std::sort(xs.begin(), xs.end());
					for (const LineSeries& s : b.series) out << ' ' << mdCell(s.name) << " |";
					out << "\n|---|";
					for (std::size_t i = 0; i < b.series.size(); ++i) out << "---:|";
					out << '\n';
					for (double x : xs) {
						out << "| " << formatFixed(x, 0) << " |";
						for (const LineSeries& s : b.series) {
							const auto it = std::find_if(s.points.begin(), s.points.end(), [&](const auto& p) { return p.first == x; });
							out << ' ' << (it == s.points.end() ? "" : axisLabel(it->second, b.yUnit)) << " |";
						}
						out << '\n';
					}
				} else if constexpr (std::is_same_v<T, Table>) {
					if (!b.title.empty()) out << "**" << b.title << "**\n\n";
					out << '|';
					for (const std::string& h : b.header) out << ' ' << mdCell(h) << " |";
					out << "\n|";
					for (std::size_t i = 0; i < b.header.size(); ++i) out << "---|";
					out << '\n';
					for (std::size_t i = 0; i < b.rows.size(); ++i) {
						out << '|';
						for (std::size_t c = 0; c < b.rows[i].size(); ++c) {
							std::string cell = b.rows[i][c];
							if (c == 0 && i < b.rowStatus.size() && (b.rowStatus[i] == Status::FAIL || b.rowStatus[i] == Status::WARN)) cell = "**" + statusName(b.rowStatus[i]) + "** " + cell;
							out << ' ' << mdCell(cell) << " |";
						}
						out << '\n';
					}
				}
			}, block);
		}
	flush();
}

std::string buildMarkdown(const RunOutput& output, const PreviousValues& previous) {
	const RunInfo& info = output.info;
	std::ostringstream out;
	out << "# Flight Report\n\n";
	out << info.engine << " · " << info.startedAt << " · " << info.buildType << " · " << info.compiler << " · search cap " << formatTime(static_cast<double>(info.searchTimeCapMs))
		<< ", depth ≤ " << info.maxSearchDepth << ", quiescence " << info.quiescenceDepth << " · ran " << formatFixed(info.totalSeconds, 1) << " s\n\n";
	if (!info.previousRun.empty()) out << "Compared with " << info.previousRun << ".\n\n";
	out << "| Status | Check | Summary |\n|---|---|---|\n";
	for (const CheckResult& r : output.results) out << "| **" << statusName(r.status) << "** | " << mdCell(r.category + " › " + r.title) << " | " << mdCell(r.summary) << " |\n";

	std::string currentCategory;
	for (const CheckResult& r : output.results) {
		if (r.category != currentCategory) { currentCategory = r.category; out << "\n## " << currentCategory << "\n"; }
		out << "\n### " << r.title << " — " << statusName(r.status) << "\n\n" << r.summary << "\n";
		mdBlocks(out, r.blocks, previous);
	}
	return out.str();
}

std::string buildQuickMarkdown(const RunOutput& output) {
	const PreviousValues none;
	std::ostringstream out;
	out << "# Quick Flight Report\n\n";
	out << output.info.engine << " · " << output.info.startedAt << " · " << output.info.buildType << " · " << output.info.compiler << " · search cap "
		<< formatTime(static_cast<double>(output.info.searchTimeCapMs)) << ", quiescence " << output.info.quiescenceDepth << "\n";
	std::vector<Block> movegen;	//perft and perft speed in one line
	for (const CheckResult& r : output.results)
		if (r.category == "Move generation") movegen.insert(movegen.end(), r.quickBlocks.begin(), r.quickBlocks.end());
	if (!movegen.empty()) { out << "\n## Move generation\n"; mdBlocks(out, movegen, none); }
	for (const CheckResult& r : output.results) {
		if (r.category == "Move generation" || r.quickBlocks.empty()) continue;
		out << "\n## " << r.title << "\n";
		mdBlocks(out, r.quickBlocks, none);
	}
	return out.str();
}

void writeFile(const fs::path& path, const std::string& content) {
	std::ofstream out(path, std::ios::binary);
	out << content;
}

} // !namespace

void writeReport(const std::string& rootText, RunOutput& output) {
	const fs::path root = fs::absolute(fs::path(rootText));
	if (output.info.quick) {	//no history: neither compared nor remembered
		const fs::path quickFolder = root / (output.info.fileStamp + "-quick");
		std::error_code quickError;
		fs::create_directories(quickFolder, quickError);
		const std::string html = buildQuickHtml(output);
		const std::string markdown = buildQuickMarkdown(output);
		writeFile(quickFolder / "quick.html", html);
		writeFile(quickFolder / "quick.md", markdown);
		writeFile(root / "latest-quick.html", html);
		writeFile(root / "latest-quick.md", markdown);
		output.reportFolder = quickFolder.string();
		output.htmlPath = (quickFolder / "quick.html").string();
		output.markdownPath = (quickFolder / "quick.md").string();
		return;
	}
	const fs::path folder = root / output.info.fileStamp;
	const fs::path history = root / "history";
	std::error_code error;
	fs::create_directories(folder, error);
	fs::create_directories(history, error);

	PreviousValues previous;
	output.info.previousRun = loadPrevious(history, output.info.fileStamp, previous);

	const std::string html = buildHtml(output, previous);
	const std::string markdown = buildMarkdown(output, previous);
	writeFile(folder / "report.html", html);
	writeFile(folder / "report.md", markdown);
	writeFile(root / "latest.html", html);
	writeFile(root / "latest.md", markdown);
	if (!output.info.cancelled) saveMetrics(history / (output.info.fileStamp + ".tsv"), output);	//half runs would spoil the comparison

	output.reportFolder = folder.string();
	output.htmlPath = (folder / "report.html").string();
	output.markdownPath = (folder / "report.md").string();
}

} // !namespace flightschool
