//flightschool: runs the test suite without the GUI
//
//	flightschool                      all default checks, report in ./flight-school-reports
//	flightschool --list               show the checks and their ids
//	flightschool --quick              the quick report only (perft, ordering, tree shape, time split)
//	flightschool --only search,movegen.perft   ids or id prefixes (= categories), comma separated
//	flightschool --cap 5000 --depth 10 --qdepth 6 --out C:/somewhere
//
//exit code: 0 = nothing failed, 1 = at least one check failed, 2 = bad arguments

#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>

#include "AttackTables.hpp"
#include "FlightSchool.hpp"
#include "RheaVersion.hpp"

namespace {
	void printUsage() {
		std::cout << "usage: flightschool [--list] [--quick] [--only ids] [--cap ms] [--depth n] [--qdepth n] [--perft-cap ms] [--out folder]\n";
	}
}

int main(int argc, char* argv[]) {
	using namespace flightschool;
	Options options;
	std::string only;
	for (int i = 1; i < argc; ++i) {
		const std::string arg = argv[i];
		const auto value = [&]() -> std::string {
			if (i + 1 >= argc) { std::cerr << arg << " needs a value\n"; std::exit(2); }
			return argv[++i];
		};
		try {
			if (arg == "--list") {
				std::string category;
				for (const CheckInfo& check : listChecks()) {
					if (check.category != category) { category = check.category; std::cout << '\n' << category << '\n'; }
					std::cout << "  " << check.id << std::string(check.id.size() < 22 ? 22 - check.id.size() : 1, ' ') << check.title << " - " << check.description << '\n';
				}
				return 0;
			}
			if (arg == "--quick") options.quick = true;
			else if (arg == "--only") only = value();
			else if (arg == "--cap") options.searchTimeCapMs = std::stoll(value());
			else if (arg == "--depth") options.maxSearchDepth = std::stoi(value());
			else if (arg == "--qdepth") options.quiescenceDepth = std::stoi(value());
			else if (arg == "--perft-cap") options.perftTimeCapMs = std::stoll(value());
			else if (arg == "--out") options.reportRoot = value();
			else if (arg == "--help" || arg == "-h") { printUsage(); return 0; }
			else { std::cerr << "unknown argument " << arg << '\n'; printUsage(); return 2; }
		} catch (const std::exception&) {
			std::cerr << "bad value for " << arg << '\n';
			return 2;
		}
	}

	//--only: exact ids or prefixes ("search" = every search check)
	std::stringstream parts(only);
	std::string part;
	while (std::getline(parts, part, ',')) {
		if (part.empty()) continue;
		bool matched = false;
		for (const CheckInfo& check : listChecks())
			if (check.id == part || check.id.rfind(part + ".", 0) == 0) { options.checks.insert(check.id); matched = true; }
		if (!matched) { std::cerr << "no check matches '" << part << "' (see --list)\n"; return 2; }
	}

	std::string lastLine;
	options.progress = [&](const std::string& message, double fraction) {
		const std::string line = "[" + std::to_string(static_cast<int>(fraction * 100)) + "%] " + message;
		if (line != lastLine) std::cout << line << '\n' << std::flush;
		lastLine = line;
	};

	initAttackTables();
	std::cout << "Flight School · " << rhea::getFullName() << '\n';
	const RunOutput output = run(options);
	int failed = 0;
	std::cout << '\n';
	for (const CheckResult& result : output.results) {
		std::cout << statusName(result.status) << std::string(9 - statusName(result.status).size(), ' ') << result.category << " > " << result.title << ": " << result.summary << '\n';
		if (result.status == Status::FAIL) ++failed;
	}
	std::cout << "\nReport: " << output.htmlPath << "\n        " << output.markdownPath << '\n';
	return failed ? 1 : 0;
}
