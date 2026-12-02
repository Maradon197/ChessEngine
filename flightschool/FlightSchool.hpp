#ifndef INCLUDED__FLIGHT_SCHOOL__FLIGHT_SCHOOL_HPP
#define INCLUDED__FLIGHT_SCHOOL__FLIGHT_SCHOOL_HPP

//Flight School: Rhea's test suite.
//Runs without the GUI (flightschool executable) or from it (toolbar button), both use this header only.
//Each check is a function in one of the categories below; a run executes the chosen ones and writes
//a report folder: report.html (charts), report.md (same content as tables) and metrics.tsv (for the next run's
//"was ..." ticks).

#include <atomic>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "Results.hpp"

namespace flightschool {

struct CheckInfo {
	std::string id;			//"movegen.perft"
	std::string category;	//"Move generation"
	std::string title;
	std::string description;
	bool defaultOn = true;	//slow or niche checks start unticked
};

struct Options {
	std::set<std::string> checks;	//ids to run, empty = all with defaultOn
	bool quick = false;	//the quick report: runs quickChecks() only (ignores checks) and writes quick.html
	long long searchTimeCapMs = 2000;	//thinking time of one search: each benchmark position gets one iterative deepening search this long at most
	int maxSearchDepth = 8;		//no search goes deeper than this
	int quiescenceDepth = 6;	//plies of captures behind the horizon, like the GUI slider
	long long perftTimeCapMs = 4000;	//a perft depth that would take longer is skipped
	std::string reportRoot = "flight-school-reports";	//a folder per run is created inside, history next to them

	//called from the running thread: what is happening and how far the run is (0..1)
	std::function<void(const std::string& message, double fraction)> progress;
	//set to true from anywhere to stop: the running check finishes early, the report is still written
	std::atomic<bool>* cancel = nullptr;
};

struct RunOutput {
	std::string reportFolder;	//absolute
	std::string htmlPath;
	std::string markdownPath;
	std::vector<CheckResult> results;
	RunInfo info;
};

const std::vector<CheckInfo>& listChecks();
const std::set<std::string>& quickChecks();	//perft, perft speed, move ordering, tree shape, where time goes, iterations
std::vector<std::string> listCategories();	//in display order

RunOutput run(const Options& options);	//blocking, call it from a worker thread in a GUI; initAttackTables() must have run

} // !namespace flightschool

#endif
