#ifndef FEN_HPP
#define FEN_HPP

#include <optional>
#include <string>

#include "DataTypes.hpp"

//FEN in and out
//parse only checks the notation, not whether the position is legal (kings, checks, ...)
namespace fen {

inline constexpr const char* START = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

std::optional<Position> parse(const std::string& text);	//nullopt if the FEN is broken
std::string build(const Position& pos);

//colors swapped and the board flipped vertically: the same position seen from the other side
//an evaluator that returns the side to move's view must give both the same score
Position mirror(const Position& pos);

std::string squareName(Square sq);	//"e4"
std::string moveToUci(Move move);	//"e2e4", "a7a8q"

} // !namespace fen

#endif
