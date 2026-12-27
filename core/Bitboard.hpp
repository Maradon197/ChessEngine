#ifndef BITBOARD
#define BITBOARD

#include <cstdint>

#if defined(_MSC_VER)
  #include <intrin.h>
  #pragma intrinsic(__popcnt64)
#endif

#include "DataTypes.hpp"

namespace BB {

	constexpr Bitboard LIGHT_SQUARES = 0x55AA55AA55AA55AAULL;	//b1, d1, ... (a1 is dark)

	constexpr Bitboard oneSquareBB(Square sq) {
		return Bitboard{ 1 } << sq;
	}
	
	constexpr Bitboard fileBB(int file) {
		return 0x0101010101010101ULL << file;
	}

	constexpr Bitboard rankBB(int rank) {
		return 0xFFULL << (8* rank);
	}

	//Verify: does compiler actually ignore inline statements?
	inline void addSquare(Bitboard& bb, Square sq) {
		bb |= (Bitboard{ 1 } << sq);
	}

	inline void remSquare(Bitboard& bb, Square sq) {
		bb = bb & ~(Bitboard{ 1 } << sq);
	}

	inline void toggleSquare(Bitboard& bb, Square sq) {
		bb ^=  (Bitboard{ 1 } << sq);	//this is a logical XOR
	}

	inline std::uint8_t popCount(Bitboard bb) {
		//use compiler-owned population counting function
	#if defined(_MSC_VER)
		return static_cast<std::uint8_t>(__popcnt64(bb));

	#elif defined(__GNUC__) || defined(__clang__)
		return static_cast<std::uint8_t>(__builtin_popcountll(bb));

	#else
		//this is ugly but it works for some Robin with a UNIX compiler from 1961
		std::uint8_t count = 0;
		while (bb) {
			count += bb & 1;
			bb >>= 1;
		}
		return count;
	#endif
	}

	constexpr Bitboard getDiagonalMask(Square sq) {
		Bitboard mask = 0;

		const int file = sq % 8;
		const int rank = sq / 8;

		//crappy runtime, but making this constexpr so the compiler
		//can optimize away
		for (int i = 1; i < 8; ++i) {
			//up-right
			if (file + i < 8 && rank + i < 8)
				mask |= Bitboard{ 1 } << (sq + 9 * i);

			//up-left
			if (file - i >= 0 && rank + i < 8)
				mask |= Bitboard{ 1 } << (sq + 7 * i);

			//down-right
			if (file + i < 8 && rank - i >= 0)
				mask |= Bitboard{ 1 } << (sq - 7 * i);

			//down-left
			if (file - i >= 0 && rank - i >= 0)
				mask |= Bitboard{ 1 } << (sq - 9 * i);
		}

		return mask;
	}

	constexpr Bitboard getFileMask(Square sq) {
		return	(0x0101010101010101ULL << (sq % 8) ^ oneSquareBB(sq));
	}

	constexpr Bitboard getRankMask(Square sq) {
		return (0xFFULL << (8 * (sq / 8)) ^ oneSquareBB(sq));	//0 is LSB so (int) /8 and then *8 is correct
	}

	constexpr Bitboard getFileRankMask(Square sq) {
		return getFileMask(sq) | getRankMask(sq);
	}

	constexpr std::uint8_t getFile(Square sq) {
		return sq % 8;
	}

	constexpr std::uint8_t getRank(Square sq) {
		return sq / 8;
	}

	constexpr Bitboard getSquareFromCoords(std::uint8_t file, std::uint8_t rank) {
		return oneSquareBB(rank * 8 + file);
	}

	inline Bitboard getLSBSquareBitboard(Bitboard bb) {
		return bb & (static_cast<Bitboard>(0)) - bb;
	}

	inline Square getSquareFromOneSquareBitboard(Bitboard bb) {
		//use compiler-owned bit scan forward function
	#if defined(_MSC_VER)
		unsigned long index;
		_BitScanForward64(&index, bb);
		return static_cast<Square>(index);

	#elif defined(__GNUC__) || defined(__clang__)
		return static_cast<Square>(__builtin_ctzll(bb));
	#else
		//ugly version
		Square index = 0;
		while (!(bb & 1)) {
			bb = bb >> 1;
			++index;
		}
		return index;
	#endif
	}

	//returns the lowest square and removes it from bb, for looping over all squares of a bitboard
	inline Square popLSB(Bitboard& bb) {
		const Square sq = getSquareFromOneSquareBitboard(bb);
		bb &= bb - 1;
		return sq;
	}

	//move every square of bb by one, squares leaving the board disappear
	constexpr Bitboard north(Bitboard bb) { return bb << 8; }
	constexpr Bitboard south(Bitboard bb) { return bb >> 8; }
	constexpr Bitboard east(Bitboard bb) { return (bb & ~fileBB(7)) << 1; }	//towards the h-file
	constexpr Bitboard west(Bitboard bb) { return (bb & ~fileBB(0)) >> 1; }	//towards the a-file
	constexpr Bitboard sideways(Bitboard bb) { return east(bb) | west(bb); }
	constexpr Bitboard forward(Color color, Bitboard bb) { return color == WHITE ? north(bb) : south(bb); }

	//all squares strictly in front of / behind bb on the same files, seen from color
	constexpr Bitboard frontSpan(Color color, Bitboard bb) {
		bb = forward(color, bb);
		//double the covered distance each time: 1, 2, 4 ranks
		bb |= color == WHITE ? bb << 8 : bb >> 8;
		bb |= color == WHITE ? bb << 16 : bb >> 16;
		bb |= color == WHITE ? bb << 32 : bb >> 32;
		return bb;
	}
	constexpr Bitboard rearSpan(Color color, Bitboard bb) { return frontSpan(!color, bb); }

	//the complete files bb has squares on
	constexpr Bitboard fileFill(Bitboard bb) { return bb | frontSpan(WHITE, bb) | frontSpan(BLACK, bb); }

	//number of king moves between two squares on an empty board
	constexpr int getDistance(Square a, Square b) {
		const int files = getFile(a) > getFile(b) ? getFile(a) - getFile(b) : getFile(b) - getFile(a);
		const int ranks = getRank(a) > getRank(b) ? getRank(a) - getRank(b) : getRank(b) - getRank(a);
		return files > ranks ? files : ranks;
	}
}
	
#endif
