//game_timer: how long Rhea thinks about the positions of real games, e.g. to choose the depth of the game review
//
//	game_timer game.pgn [more.pgn ...]		depth 11 and 12
//	game_timer --depth 10 --depth 12 game.pgn	other depths, one line of results for each
//	game_timer --qdepth 3 game.pgn			quiescence depth, 10 by default like in the review
//
//plays through the first game of each PGN and searches every position to the full depth, one thread, no time limit
//build it in Release, the other builds are a lot slower
//exit code: 0 = fine, 1 = a PGN couldn't be read, 2 = bad arguments

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <numeric>
#include <sstream>
#include <string>
#include <vector>

#include "AttackTables.hpp"
#include "BoardState.hpp"
#include "LegalMoveGenerator.hpp"

#include "Evaluator.hpp"
#include "PgnReader.hpp"
#include "Searcher.hpp"

namespace {
	void timeGame(const std::string& file, const std::vector<Move>& moves, int depth, int quiescence_depth) {
		const auto searcher = std::make_unique<Searcher>();		//too big for the stack
		searcher->setMaxQuiescenceDepth(quiescence_depth);
		LegalMoveGenerator generator;
		Evaluator evaluator;
		BoardState board;
		board.setStartingPosition();

		std::vector<double> seconds;
		double worst = -1.0;
		std::size_t worst_ply = 0;
		for (std::size_t ply = 0; ply <= moves.size(); ++ply) {
			const Position position = board.getPosition();	//copy: the generator makes and unmakes moves on board
			const MoveList legal = generator.generateLegalMovesInPosition(position, board);
			if (board.getGameStatus(legal).reason == GameEndingReason::NONE) {	//nothing to search in a finished game
				const auto start = std::chrono::steady_clock::now();
				searcher->searchPosition(board, generator, evaluator, depth, SearchLimits::NO_SEARCH_TIME_LIMIT);
				seconds.push_back(std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
				if (seconds.back() > worst) {
					worst = seconds.back();
					worst_ply = ply;
				}
			}
			if (ply < moves.size()) board.makeMove(moves[ply]);
		}

		const double total = std::accumulate(seconds.begin(), seconds.end(), 0.0);
		std::sort(seconds.begin(), seconds.end());
		std::cout << file << ", depth " << depth << ": " << seconds.size() << " positions in "
			<< std::fixed << std::setprecision(2) << total << " s, average " << total / static_cast<double>(seconds.size())
			<< " s, median " << seconds[seconds.size() / 2] << " s, worst " << worst
			<< " s (after half-move " << worst_ply << ")" << std::endl;
	}
}

int main(int argc, char* argv[]) {
	std::vector<int> depths;
	std::vector<std::string> files;
	int quiescence_depth = 10;
	bool arguments_fine = true;

	for (int i = 1; i < argc; ++i) {
		const std::string arg = argv[i];
		if (arg == "--depth" || arg == "--qdepth") {
			const int value = i + 1 < argc ? std::atoi(argv[++i]) : -1;
			if (value < (arg == "--depth" ? 1 : 0) || value >= SearchLimits::MAX_DEPTH) arguments_fine = false;
			else if (arg == "--depth") depths.push_back(value);
			else quiescence_depth = value;
		}
		else if (arg.starts_with("--")) arguments_fine = false;
		else files.push_back(arg);
	}
	if (!arguments_fine || files.empty()) {
		std::cerr << "usage: game_timer [--depth n]... [--qdepth n] game.pgn...\n";
		return 2;
	}
	if (depths.empty()) depths = { 11, 12 };

	initAttackTables();
	bool all_fine = true;
	for (const std::string& file : files) {
		std::ifstream input(file);
		std::stringstream text;
		text << input.rdbuf();
		const PgnReader::Game game = PgnReader::read(text.str());
		if (!input || !game.ok()) {
			std::cerr << file << ": " << (input ? game.error : "can't be opened") << '\n';
			all_fine = false;
			continue;
		}
		for (int depth : depths) timeGame(file, game.moves, depth, quiescence_depth);
	}
	return all_fine ? 0 : 1;
}
