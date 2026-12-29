//rhea_cli: Rhea without the GUI. Reads one FEN per line from stdin, writes one JSON object per line
//
//	rhea_cli                     static eval only
//	rhea_cli --depth 8           + search result
//	rhea_cli --qdepth 10         quiescence depth for the search
//	rhea_cli --raw               + raw values of all components, in the order of ComponentId
//
//all evals are centipawns from the side to move's view, own/enemy too
//exit code: 0 = fine, 1 = at least one broken FEN, 2 = bad arguments

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

#include "AttackTables.hpp"
#include "BoardState.hpp"
#include "LegalMoveGenerator.hpp"

#include "AllRawValues.hpp"
#include "Evaluator.hpp"
#include "Fen.hpp"
#include "Searcher.hpp"

namespace {
	long toCentipawns(EvalValue eval) { return std::lround(eval * 100.0f); }

	void printSide(const char* name, const AllRawValues& raw, Color color) {
		std::cout << ",\"" << name << "\":[";
		for (std::size_t i = 0; i < RAW_VALUES_PER_SIDE; ++i)
			std::cout << (i ? "," : "") << raw.sides[color][i];
		std::cout << ']';
	}
}

int main(int argc, char* argv[]) {
	int depth = 0;
	int quiescence_depth = 10;
	bool with_raw_values = false;

	for (int i = 1; i < argc; ++i) {
		const std::string arg = argv[i];
		if (arg == "--raw") { with_raw_values = true; continue; }
		if ((arg == "--depth" || arg == "--qdepth") && i + 1 < argc) {
			const int value = std::atoi(argv[++i]);
			if (value >= 0 && value < SearchLimits::MAX_DEPTH) {
				(arg == "--depth" ? depth : quiescence_depth) = value;
				continue;
			}
		}
		std::cerr << "usage: rhea_cli [--depth n] [--qdepth n] [--raw] < fens.txt\n";
		return 2;
	}

	initAttackTables();
	Evaluator evaluator;
	LegalMoveGenerator generator;
	bool all_fine = true;

	std::string line;
	while (std::getline(std::cin, line)) {
		if (!line.empty() && line.back() == '\r') line.pop_back();
		if (line.empty()) continue;

		const auto pos = fen::parse(line);
		if (!pos || !pos->pieces[WHITE][KING] || !pos->pieces[BLACK][KING]) {
			std::cout << "{\"error\":\"broken FEN\"}" << std::endl;	//still one line per input line
			all_fine = false;
			continue;
		}

		std::cout << "{\"static\":" << toCentipawns(evaluator.overallScore(*pos));
		if (depth > 0) {
			BoardState board;
			board.setPosition(*pos);
			const auto searcher = std::make_unique<Searcher>();	//a new one each time: no leftovers in the transposition table
			searcher->setMaxQuiescenceDepth(quiescence_depth);
			const SearchResult result = searcher->searchPosition(board, generator, evaluator, depth, SearchLimits::NO_SEARCH_TIME_LIMIT);
			std::cout << ",\"search\":" << toCentipawns(result.evaluation) << ",\"depth\":" << result.calculatedDepth;
			if (result.bestMove) std::cout << ",\"move\":\"" << fen::moveToUci(result.bestMove) << '"';
		}
		if (with_raw_values) {
			AllRawValues raw;
			collectAllRawValues(*pos, raw);
			printSide("own", raw, pos->side_to_move);
			printSide("enemy", raw, !pos->side_to_move);
		}
		std::cout << '}' << std::endl;
	}
	return all_fine ? 0 : 1;
}
