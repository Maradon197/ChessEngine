#ifndef PGNREADER
#define PGNREADER

#include <string>
#include <utility>
#include <vector>

#include "DataTypes.hpp"

//reads the first game of a PGN text: its tags and the main line, played from the starting position
//comments, variations, move numbers and annotations (!, ?, $1) are skipped; every move has to be legal
//games with a [FEN] / [SetUp "1"] tag (other starting positions) are refused for now
namespace PgnReader {
	struct Game {
		std::vector<std::pair<std::string, std::string>> tags;	//in file order, e.g. {"White", "Player"}
		std::vector<Move> moves;
		GameStatus status;	//from the result token / tag; the reason only for checkmate and stalemate on the board
		std::string error;	//empty when the text could be read

		std::string getTag(const std::string& name) const;	//empty when missing
		bool ok() const { return error.empty(); }
	};

	Game read(const std::string& text);
}

#endif
