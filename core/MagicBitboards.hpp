#ifndef INCLUDED__CHESS_CORE__MAGIC_BITBOARDS_HPP
#define INCLUDED__CHESS_CORE__MAGIC_BITBOARDS_HPP

#include "DataTypes.hpp"
#include "Bitboard.hpp"

//Every possible bishop / rook attack is calculated once at startup, afterwards it is only looked up.
//The magic number turns the pieces standing in the way into the index of the right entry:
//index = (relevant blockers * magic) >> shift

void initMagicBitboards();	//called by initAttackTables

//attacked squares without own pieces, the first enemy piece in each direction is included
Bitboard getBishopAttacksMagic(Square sq, Bitboard own_occupancy, Bitboard enemy_occupancy);
Bitboard getRookAttacksMagic(Square sq, Bitboard own_occupancy, Bitboard enemy_occupancy);

#endif //!INCLUDED__CHESS_CORE__MAGIC_BITBOARDS_HPP
