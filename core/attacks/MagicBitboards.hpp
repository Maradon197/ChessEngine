#ifndef INCLUDED__CHESS_CORE__MAGIC_BITBOARDS_HPP
#define INCLUDED__CHESS_CORE__MAGIC_BITBOARDS_HPP

#include <cstddef>

#include "DataTypes.hpp"
#include "Bitboard.hpp"

//in the header so the lookups can be inlined: they are the most frequently called functions of the engine
namespace magic_bitboards {
	struct Magic {
		Bitboard mask = 0;	//Where do blockers matter?
		Bitboard magic = 0;
		int shift = 0;
		Bitboard* attacks = nullptr;	//this square's part of the table

		std::size_t getIndex(Bitboard occupancy) const {
			return static_cast<std::size_t>(((occupancy & mask) * magic) >> shift);
		}
	};

	extern Magic bishop_magics[64];
	extern Magic rook_magics[64];
}

void initMagicBitboards();

inline Bitboard getBishopAttacksMagic(Square sq, Bitboard own_occupancy, Bitboard enemy_occupancy) {
	const magic_bitboards::Magic& entry = magic_bitboards::bishop_magics[sq];
	return entry.attacks[entry.getIndex(own_occupancy | enemy_occupancy)] & ~own_occupancy;
}

inline Bitboard getRookAttacksMagic(Square sq, Bitboard own_occupancy, Bitboard enemy_occupancy) {
	const magic_bitboards::Magic& entry = magic_bitboards::rook_magics[sq];
	return entry.attacks[entry.getIndex(own_occupancy | enemy_occupancy)] & ~own_occupancy;
}

#endif //!INCLUDED__CHESS_CORE__MAGIC_BITBOARDS_HPP
