//eval_lab: the C++ part. Built by build.py inside a private copy of the engine
//
//	lab sample  <book> <out> <offset> <seconds> [depth 5]		quiet positions from inside Rhea's own search
//	lab extract <labelled> <out>								raw values of labelled positions -> out.bin, out.game
//	lab time    <labelled> [weights...]							ns per evaluation
//	lab nodes   <labelled> [weights...]							tree size and ns per node at depth 7
//	lab match   <book> <A> <B> <offset> <seconds> <ms | -depth>	games in pairs with swapped colors, one line of results
//
//book: one FEN per line. weights, A, B: a file from fit.py, or - for the evaluation compiled into the engine
//labelled: "game <tab> FEN <tab> centipawns", from label.py

#include <atomic>
#include <chrono>
#include <fstream>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#define private public	//only for the node counter
#include "Searcher.hpp"
#undef private
#include "AttackDetector.hpp"
#include "AttackTables.hpp"
#include "Fen.hpp"
#include "PseudoLegalMoveGenerator.hpp"
#include "lab.hpp"

namespace {
	using Clock = std::chrono::steady_clock;
	constexpr int QUIESCENCE_DEPTH = 10;
	const int THREADS = static_cast<int>(std::max(1u, std::thread::hardware_concurrency()));

	double secondsSince(Clock::time_point start) { return std::chrono::duration<double>(Clock::now() - start).count(); }

	[[noreturn]] void fail(const std::string& message) { std::cerr << message << '\n'; std::exit(1); }

	std::vector<std::string> readLines(const std::string& path) {
		std::ifstream file(path);
		if (!file) fail("can't read " + path);
		std::vector<std::string> lines;
		for (std::string line; std::getline(file, line);) if (!line.empty()) lines.push_back(line);
		return lines;
	}

	Position parse(const std::string& text) {
		const auto pos = fen::parse(text);
		if (!pos) fail("broken FEN: " + text);
		return *pos;
	}

	struct Labelled { int game; Position pos; int label; };
	Labelled parseLabelled(const std::string& line) {
		const auto first = line.find('\t'), last = line.rfind('\t');
		return { std::stoi(line), parse(line.substr(first + 1, last - first - 1)), std::stoi(line.substr(last + 1)) };
	}

	//"-" = nullptr = the evaluation compiled in
	std::unique_ptr<LabWeights> loadWeights(const std::string& path) {
		if (path == "-") return nullptr;
		auto weights = std::make_unique<LabWeights>();
		if (!weights->load(path.c_str())) fail("can't read weights " + path);
		return weights;
	}

	template <typename F>
	void onAllThreads(F&& work) {
		std::vector<std::thread> threads;
		for (int i = 0; i < THREADS; ++i) threads.emplace_back(work, i);
		for (auto& thread : threads) thread.join();
	}

	//can the side to move get above bound with captures alone?
	bool capturesReach(BoardState& board, Evaluator& evaluator, float bound, int depth) {
		if (evaluator.overallScore(board.getPosition()) > bound) return true;
		if (depth == 0) return false;
		const Color us = board.getPosition().side_to_move;
		const MoveList captures = getPseudoLegalCapturesInPosition(board.getPosition());
		for (std::size_t i = 0; i < captures.count; ++i) {
			board.makeMove(captures.moves[i]);
			const bool success = !isInCheck(us, board.getPosition()) && !capturesReach(board, evaluator, -bound - 0.0001f, depth - 1);
			board.unmakeMove();
			if (success) return true;
		}
		return false;
	}
	bool isQuiet(const Position& pos) {
		if (isInCheck(pos.side_to_move, pos)) return false;
		Evaluator evaluator;
		BoardState board;
		board.setPosition(pos);
		return !capturesReach(board, evaluator, evaluator.overallScore(pos) + 0.005f, 12);
	}

	//---------------------------------------------------------------- sample
	thread_local std::mt19937 rng;
	thread_local std::vector<Position>* sampled = nullptr;

	void sample(const std::string& book_path, const std::string& out, int offset, double seconds, int depth) {
		const auto book = readLines(book_path);
		std::ofstream file(out, std::ios::app);
		std::atomic<int> next{ 0 };
		std::mutex mutex;
		long total = 0;
		const auto start = Clock::now();
		onAllThreads([&](int id) {
			rng.seed(offset * 31 + id);
			LAB_TT_MB = 8;
			Searcher searcher;
			searcher.setMaxQuiescenceDepth(QUIESCENCE_DEPTH);
			LegalMoveGenerator generator;
			Evaluator evaluator;
			std::vector<Position> positions;
			sampled = &positions;
			while (secondsSince(start) < seconds) {
				const int game = offset + next++;
				BoardState board;
				board.setPosition(parse(book[game % book.size()]));
				positions.clear();
				for (int ply = 0; ply < 240; ++ply) {
					const MoveList legal = generator.generateLegalMovesInPosition(board.getPosition(), board);
					if (board.getGameStatus(legal).reason != GameEndingReason::NONE) break;
					Move move = legal.moves[rng() % legal.count];
					if (rng() % 12 != 0) {		//sometimes a random move: more variety
						LAB_ON_EVAL = [](const Position& pos) { if (rng() % 1500 == 0) sampled->push_back(pos); };
						const SearchResult result = searcher.searchPosition(board, generator, evaluator, depth, 0);
						LAB_ON_EVAL = nullptr;
						if (std::abs(result.evaluation) > 12.0f) break;
						move = result.bestMove;
					}
					board.makeMove(move);
				}
				std::ostringstream text;
				long kept = 0;
				for (const Position& pos : positions)
					if (isQuiet(pos)) { text << game << '\t' << fen::build(pos) << '\n'; ++kept; }
				std::lock_guard lock(mutex);
				file << text.str();
				total += kept;
			}
		});
		std::printf("%ld positions, next offset %d\n", total, offset + static_cast<int>(next));
	}

	//---------------------------------------------------------------- extract
	//row (int16): raw values own, enemy | pawns to queens own, enemy | label | the engine's static evaluation
	void extract(const std::string& path, const std::string& out) {
		std::ofstream rows(out + ".bin", std::ios::binary), games(out + ".game", std::ios::binary);
		Evaluator evaluator;
		long count = 0;
		for (const std::string& line : readLines(path)) {
			const Labelled entry = parseLabelled(line);
			const Color us = entry.pos.side_to_move;
			AllRawValues raw;
			collectAllRawValues(entry.pos, raw);
			std::vector<std::int16_t> row(raw.sides[us].begin(), raw.sides[us].end());
			row.insert(row.end(), raw.sides[!us].begin(), raw.sides[!us].end());
			for (const Color color : { us, !us })
				for (int type = PAWN; type <= QUEEN; ++type) row.push_back(static_cast<std::int16_t>(BB::popCount(entry.pos.pieces[color][type])));
			row.push_back(static_cast<std::int16_t>(entry.label));
			row.push_back(static_cast<std::int16_t>(std::lround(evaluator.overallScore(entry.pos) * 100.0f)));
			rows.write(reinterpret_cast<const char*>(row.data()), static_cast<std::streamsize>(row.size() * sizeof(std::int16_t)));
			const std::int32_t game = entry.game;
			games.write(reinterpret_cast<const char*>(&game), sizeof(game));
			++count;
		}
		std::printf("%ld rows\n", count);
	}

	//---------------------------------------------------------------- time, nodes
	void timeEvals(const std::vector<std::string>& lines, const std::vector<std::string>& names) {
		std::vector<Position> positions;
		for (std::size_t i = 0; i < lines.size() && positions.size() < 4000; ++i) positions.push_back(parseLabelled(lines[i]).pos);
		Evaluator evaluator;
		volatile float sink = 0.0f;
		for (const std::string& name : names) {
			const auto weights = loadWeights(name);
			LAB_WEIGHTS = weights.get();
			double best = 1e9;
			for (int round = 0; round < 200; ++round) {
				float sum = 0.0f;
				const auto start = Clock::now();
				for (const Position& pos : positions) sum += evaluator.overallScore(pos);
				best = std::min(best, secondsSince(start));
				sink = sink + sum;
			}
			std::printf("%-24s %.1f ns\n", name.c_str(), best * 1e9 / positions.size());
		}
	}

	void countNodes(const std::vector<std::string>& lines, const std::vector<std::string>& names) {
		LAB_TT_MB = 4;
		for (const std::string& name : names) {
			const auto weights = loadWeights(name);
			LAB_WEIGHTS = weights.get();
			Searcher searcher;
			searcher.setMaxQuiescenceDepth(QUIESCENCE_DEPTH);
			LegalMoveGenerator generator;
			Evaluator evaluator;
			double nodes = 0.0;
			const auto start = Clock::now();
			for (std::size_t i = 0; i < 300; ++i) {
				BoardState board;
				board.setPosition(parseLabelled(lines[i * lines.size() / 300]).pos);
				searcher.searchPosition(board, generator, evaluator, 7, 0);
				nodes += static_cast<double>(searcher.nodeCount);
			}
			std::printf("%-24s %.0f nodes, %.0f ns per node\n", name.c_str(), nodes, secondsSince(start) * 1e9 / nodes);
		}
	}

	//---------------------------------------------------------------- match
	void match(const std::vector<std::string>& book, const std::string& a, const std::string& b, int offset, double seconds, int limit) {
		const std::unique_ptr<LabWeights> weights[2] = { loadWeights(a), loadWeights(b) };
		std::atomic<int> next{ 0 };
		std::mutex mutex;
		long wins = 0, draws = 0, losses = 0, pair_scores[5] = {}, moves[2] = {};
		double depths[2] = {};
		const auto start = Clock::now();
		onAllThreads([&](int) {
			LAB_TT_MB = 4;
			const std::unique_ptr<Searcher> searchers[2] = { std::make_unique<Searcher>(), std::make_unique<Searcher>() };
			for (const auto& searcher : searchers) searcher->setMaxQuiescenceDepth(QUIESCENCE_DEPTH);
			LegalMoveGenerator generator;
			Evaluator evaluator;
			while (secondsSince(start) < seconds) {
				const std::string& opening = book[(offset + next++) % book.size()];
				int pair_score = 0;
				for (const Color a_plays : { WHITE, BLACK }) {
					BoardState board;
					board.setPosition(parse(opening));
					int score = 1;		//0 loss, 1 draw, 2 win for A
					long made[2] = {};
					double depth_sum[2] = {};
					for (int ply = 0; ply < 500; ++ply) {
						const MoveList legal = generator.generateLegalMovesInPosition(board.getPosition(), board);
						const GameStatus status = board.getGameStatus(legal);
						if (status.reason != GameEndingReason::NONE) {
							if (status.result != GameResult::DRAW) score = (status.result == GameResult::WHITE_WIN) == (a_plays == WHITE) ? 2 : 0;
							break;
						}
						const int player = board.getPosition().side_to_move == a_plays ? 0 : 1;
						LAB_WEIGHTS = weights[player].get();
						const SearchResult result = limit < 0
							? searchers[player]->searchPosition(board, generator, evaluator, -limit, 0)
							: searchers[player]->searchPosition(board, generator, evaluator, SearchLimits::ITERATIVE_DEEPENING, limit);
						depth_sum[player] += result.calculatedDepth;
						++made[player];
						board.makeMove(result.bestMove);
					}
					pair_score += score;
					std::lock_guard lock(mutex);
					++(score == 2 ? wins : score == 1 ? draws : losses);
					for (int i = 0; i < 2; ++i) { depths[i] += depth_sum[i]; moves[i] += made[i]; }
				}
				std::lock_guard lock(mutex);
				++pair_scores[pair_score];
			}
		});
		std::printf("%s %s %d %d %d %ld %ld %ld %ld %ld %ld %ld %ld %.2f %.2f\n", a.c_str(), b.c_str(), limit, offset, static_cast<int>(next),
			wins, draws, losses, pair_scores[0], pair_scores[1], pair_scores[2], pair_scores[3], pair_scores[4], depths[0] / moves[0], depths[1] / moves[1]);
	}
}//!namespace

int main(int argc, char** argv) {
	initAttackTables();
	const std::vector<std::string> args(argv + 1, argv + argc);
	const std::string mode = args.empty() ? "" : args[0];
	const auto weightNames = [&] {
		std::vector<std::string> names(args.begin() + 2, args.end());
		names.insert(names.begin(), "-");
		return names;
	};
	if (mode == "sample" && args.size() >= 5) sample(args[1], args[2], std::stoi(args[3]), std::stod(args[4]), args.size() > 5 ? std::stoi(args[5]) : 5);
	else if (mode == "extract" && args.size() == 3) extract(args[1], args[2]);
	else if (mode == "time" && args.size() >= 2) timeEvals(readLines(args[1]), weightNames());
	else if (mode == "nodes" && args.size() >= 2) countNodes(readLines(args[1]), weightNames());
	else if (mode == "match" && args.size() == 7) match(readLines(args[1]), args[2], args[3], std::stoi(args[4]), std::stod(args[5]), std::stoi(args[6]));
	else fail("usage: see the top of util/eval_lab/lab.cpp");
}
