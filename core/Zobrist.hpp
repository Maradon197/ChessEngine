#ifndef INCLUDED__CHESS_ENGINE__CORE__ZOBRIST_HPP
#define INCLUDED__CHESS_ENGINE__CORE__ZOBRIST_HPP

#include <cstdint>

#include "DataTypes.hpp"

namespace Zobrist {
	using Key = std::uint64_t;

	namespace detail {
		constexpr Key splitMix64(Key& state) {
			state += 0x9E3779B97F4A7C15ULL;					//2^64 divided by golden ratio (I stole this from chessprogrammingwiki)
			Key z = state;
			z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;	//scramblers from chessprogrammingwiki as well
			z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
			return z ^ (z >> 31);
		}

		struct KeyTables {
			Key piece_square[2][6][64]{};   //[color][piece type][square]
			Key castling[16]{};
			Key ep_file[8]{};
			Key side_to_move{};
		};

		constexpr KeyTables generateKeyTables() {
			KeyTables tables{};
			//fixed key "RHEA" (in ASCII) for reproducible bugs yay
			Key state = 0x52484541ULL;

			for (int color = WHITE; color <= BLACK; ++color)
				for (int type = PAWN; type <= KING; ++type)
					for (int sq = 0; sq < 64; ++sq)
						tables.piece_square[color][type][sq] = splitMix64(state);

			for (int rights = 0; rights < 16; ++rights)
				tables.castling[rights] = splitMix64(state);

			for (int file = 0; file < 8; ++file)
				tables.ep_file[file] = splitMix64(state);

			tables.side_to_move = splitMix64(state);
			return tables;
		}
	}//!namespace detail

	inline constexpr detail::KeyTables TABLES = detail::generateKeyTables();

	//the tables to XOR with, e.g. key ^= Zobrist::pieceSquare[WHITE][KNIGHT][sq];
	inline constexpr auto& pieceSquare = TABLES.piece_square;
	inline constexpr auto& castling = TABLES.castling;
	inline constexpr auto& epFile = TABLES.ep_file;
	inline constexpr Key sideToMove = TABLES.side_to_move;

	//slow but obviously correct: builds the key by looking at the whole position.
	//For (re)initialising a key (starting position, setPosition, etc)
	Key computeKeyFromScratch(const Position& pos);
}//!namespace Zobrist

#endif //!INCLUDED__CHESS_ENGINE__CORE__ZOBRIST_HPP
