#ifndef INCLUDED__CHESS_CORE__MAGIC_BITBOARDS_HPP
#define INCLUDED__CHESS_CORE__MAGIC_BITBOARDS_HPP

#include "DataTypes.hpp"
#include "Bitboard.hpp"

void initMagicBitboards();
Bitboard getBishopAttacksMagic(Square sq, Bitboard own_occupancy, Bitboard enemy_occupancy);
Bitboard getRookAttacksMagic(Square sq, Bitboard own_occupancy, Bitboard enemy_occupancy);

#endif //!INCLUDED__CHESS_CORE__MAGIC_BITBOARDS_HPP
