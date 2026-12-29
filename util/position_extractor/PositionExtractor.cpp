//position_extractor: turns labelled positions into a training set of Rhea's component values
//
//	position_extractor <source folder> <output folder>
//
//source folder, same layout as github.com/r2dev2/ChessData:
//	fens/X.txt    one FEN per line
//	evals/X.txt   one label per line, centipawns from White's view ("#..." = mate, skipped)
//output: see database/README.md. Row n is the same position in every file
//
//kept: quiet positions (not in check, no capture sequence improves Rhea's static eval), labels up to +-3000 cp,
//every position once (mirrored with swapped colors counts as the same)

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <unordered_set>
#include <vector>

#include "AttackDetector.hpp"
#include "AttackTables.hpp"
#include "Bitboard.hpp"
#include "BoardState.hpp"
#include "DataTypes.hpp"
#include "PseudoLegalMoveGenerator.hpp"

#include "AllRawValues.hpp"
#include "Evaluator.hpp"
#include "Fen.hpp"

namespace fs = std::filesystem;

namespace {
	constexpr int MAX_LABEL = 3000;
	constexpr EvalValue QUIET_TOLERANCE = 0.005f;	//pawns
	constexpr int MAX_CAPTURE_DEPTH = 12;
	constexpr std::size_t CHUNK_SIZE = 65536;
	constexpr std::size_t MATERIAL_COUNTS = 10;		//pawn to queen, own then enemy

	//numpy's .npy format, the row count goes into the header at the end
	template <typename T>
	class NpyWriter {
	private:
		std::ofstream file;
		std::vector<T> buffer;	//written once per chunk: many small writes are slow
		std::string type;
		std::size_t columns;	//0: one-dimensional

		void writeHeader(std::size_t rows) {
			std::string header = "{'descr': '" + type + "', 'fortran_order': False, 'shape': (" + std::to_string(rows) + ","
				+ (columns ? std::to_string(columns) : "") + "), }";
			header.resize(117, ' ');
			header += '\n';		//10 + 118 = 128 bytes
			file.seekp(0);
			file.write("\x93NUMPY\x01\x00\x76\x00", 10);
			file.write(header.data(), static_cast<std::streamsize>(header.size()));
		}
	public:
		NpyWriter(const fs::path& path, std::string type, std::size_t columns = 0)
			: file(path, std::ios::binary), type(std::move(type)), columns(columns) {
			file.exceptions(std::ios::failbit | std::ios::badbit);	//e.g. disk full
			writeHeader(0);
		}
		void add(const T* values, std::size_t count) { buffer.insert(buffer.end(), values, values + count); }
		void flush() {
			file.write(reinterpret_cast<const char*>(buffer.data()), static_cast<std::streamsize>(buffer.size() * sizeof(T)));
			buffer.clear();
		}
		void finish(std::size_t rows) { flush(); writeHeader(rows); file.close(); }
	};

	struct Row {
		std::string fen;
		int whiteLabel = 0;
		std::uint32_t game = 0;

		bool keep = false;
		std::uint64_t hash = 0;
		std::int16_t label = 0;
		std::int16_t rheaStatic = 0;
		std::array<std::uint8_t, MATERIAL_COUNTS> material{};
		std::array<std::int16_t, 2 * RAW_VALUES_PER_SIDE> values{};
	};

	//null window: can the side to move get above [bound] with captures alone?
	bool capturesReach(BoardState& board, Evaluator& evaluator, EvalValue bound, int depth) {
		if (evaluator.overallScore(board.getPosition()) > bound) return true;
		if (depth == 0) return false;

		const Color us = board.getPosition().side_to_move;
		const MoveList captures = getPseudoLegalCapturesInPosition(board.getPosition());
		for (std::size_t i = 0; i < captures.count; ++i) {
			board.makeMove(captures.moves[i]);
			const bool success = !isInCheck(us, board.getPosition())
				&& !capturesReach(board, evaluator, -bound - 0.0001f, depth - 1);
			board.unmakeMove();
			if (success) return true;
		}
		return false;
	}

	std::uint64_t hashOf(const Position& pos) {
		const Position view = pos.side_to_move == WHITE ? pos : fen::mirror(pos);
		std::uint64_t hash = 1469598103934665603ull;
		for (const auto& side : view.pieces) {
			for (const Bitboard pieces : side) {
				hash = (hash ^ pieces) * 0x9E3779B97F4A7C15ull;
				hash ^= hash >> 31;
			}
		}
		return hash ^ (view.castling_rights * 7919ull);
	}

	void fillRow(Row& row, Evaluator& evaluator) {
		const auto pos = fen::parse(row.fen);
		if (!pos || !pos->pieces[WHITE][KING] || !pos->pieces[BLACK][KING] || isInCheck(pos->side_to_move, *pos)) return;

		const EvalValue eval = evaluator.overallScore(*pos);
		BoardState board;
		board.setPosition(*pos);
		if (capturesReach(board, evaluator, eval + QUIET_TOLERANCE, MAX_CAPTURE_DEPTH)) return;

		const Color us = pos->side_to_move;
		AllRawValues raw;
		collectAllRawValues(*pos, raw);
		std::copy(raw.sides[us].begin(), raw.sides[us].end(), row.values.begin());
		std::copy(raw.sides[!us].begin(), raw.sides[!us].end(), row.values.begin() + RAW_VALUES_PER_SIDE);
		for (int type = PAWN; type <= QUEEN; ++type) {
			row.material[type] = static_cast<std::uint8_t>(BB::popCount(pos->pieces[us][type]));
			row.material[5 + type] = static_cast<std::uint8_t>(BB::popCount(pos->pieces[!us][type]));
		}
		row.label = static_cast<std::int16_t>(us == WHITE ? row.whiteLabel : -row.whiteLabel);
		row.rheaStatic = static_cast<std::int16_t>(std::clamp(std::lround(eval * 100.0f), -32000l, 32000l));
		row.hash = hashOf(*pos);
		row.keep = true;
	}

	void fillRows(std::vector<Row>& rows) {
		const std::size_t thread_count = std::max(1u, std::thread::hardware_concurrency());
		std::vector<std::thread> threads;
		for (std::size_t t = 0; t < thread_count; ++t) {
			threads.emplace_back([&rows, t, thread_count] {
				Evaluator evaluator;
				for (std::size_t i = t; i < rows.size(); i += thread_count) fillRow(rows[i], evaluator);
			});
		}
		for (std::thread& thread : threads) thread.join();
	}

	//@return: false if the label is missing, a mate or too big
	bool parseLabel(const std::string& text, int& label) {
		if (text.find('#') != std::string::npos) return false;
		try { label = std::stoi(text); }
		catch (const std::exception&) { return false; }
		return std::abs(label) <= MAX_LABEL;
	}

	void run(const fs::path& source, const fs::path& output) {
		std::vector<std::string> names;
		for (const auto& entry : fs::directory_iterator(source / "evals"))
			if (entry.path().extension() == ".txt") names.push_back(entry.path().filename().string());
		std::sort(names.begin(), names.end());

		fs::create_directories(output);
		std::ofstream fens(output / "fens.txt", std::ios::binary);
		fens.exceptions(std::ios::failbit | std::ios::badbit);
		NpyWriter<std::int16_t> values(output / "raw_values.npy", "<i2", 2 * RAW_VALUES_PER_SIDE);
		NpyWriter<std::uint8_t> materials(output / "material.npy", "|u1", MATERIAL_COUNTS);
		NpyWriter<std::int16_t> labels(output / "label.npy", "<i2");
		NpyWriter<std::int16_t> statics(output / "rhea_static.npy", "<i2");
		NpyWriter<std::uint32_t> games(output / "game.npy", "<u4");

		std::unordered_set<std::uint64_t> seen;
		std::size_t read = 0, kept = 0;
		std::uint32_t game = 0;
		std::vector<Row> rows;
		std::string fen_buffer;

		const auto flush = [&] {
			fillRows(rows);
			for (const Row& row : rows) {
				if (!row.keep || !seen.insert(row.hash).second) continue;
				fen_buffer += row.fen;
				fen_buffer += '\n';
				values.add(row.values.data(), row.values.size());
				materials.add(row.material.data(), row.material.size());
				labels.add(&row.label, 1);
				statics.add(&row.rheaStatic, 1);
				games.add(&row.game, 1);
				++kept;
			}
			rows.clear();

			fens.write(fen_buffer.data(), static_cast<std::streamsize>(fen_buffer.size()));
			fen_buffer.clear();
			values.flush();
			materials.flush();
			labels.flush();
			statics.flush();
			games.flush();
		};

		for (const std::string& name : names) {
			std::ifstream fen_file(source / "fens" / name), label_file(source / "evals" / name);
			if (!fen_file) { std::cerr << name << ": no FENs, skipped\n"; continue; }

			int last_move_number = 0;
			++game;
			std::string line, label_text;
			while (std::getline(fen_file, line) && std::getline(label_file, label_text)) {
				++read;
				if (!line.empty() && line.back() == '\r') line.pop_back();

				//the files are whole games in a row: a move number that drops means a new game
				const std::size_t space = line.find_last_of(' ');
				const int move_number = space == std::string::npos ? 0 : std::atoi(line.c_str() + space);
				if (move_number < last_move_number) ++game;
				last_move_number = move_number;

				Row row;
				if (!parseLabel(label_text, row.whiteLabel)) continue;
				row.fen = line;
				row.game = game;
				rows.push_back(std::move(row));
				if (rows.size() >= CHUNK_SIZE) flush();
			}
			flush();
			std::cout << name << ": " << kept << " kept of " << read << " so far" << std::endl;
		}

		values.finish(kept);
		materials.finish(kept);
		labels.finish(kept);
		statics.finish(kept);
		games.finish(kept);
	}
}

int main(int argc, char* argv[]) {
	if (argc != 3) {
		std::cerr << "usage: position_extractor <source folder> <output folder>\n";
		return 2;
	}
	initAttackTables();
	try { run(argv[1], argv[2]); }
	catch (const std::exception& error) {
		std::cerr << "failed: " << error.what() << '\n';
		return 1;
	}
	return 0;
}
