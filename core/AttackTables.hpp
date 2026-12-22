#ifndef ATTACKTABLES
#define ATTACKTABLES

#include "DataTypes.hpp"
#include "Bitboard.hpp"

void initAttackTables();

Bitboard getPawnAttacks(Color color, Square sq);
Bitboard getKnightAttacks(Square sq);
Bitboard getKingAttacks(Square sq);

Bitboard getBishopAttacks(Square sq, Bitboard own_occupancy, Bitboard enemy_occupancy);
Bitboard getRookAttacks(Square sq, Bitboard own_occupancy, Bitboard enemy_occupancy);
Bitboard getQueenAttacks(Square sq, Bitboard own_occupancy, Bitboard enemy_occupancy);

//attacks of any piece type, own pieces included (= squares the piece controls)
Bitboard getPieceAttacks(PieceType type, Color color, Square sq, Bitboard occupancy);
//attacks of all given pawns at once
Bitboard getAllPawnAttacks(Color color, Bitboard pawns);
//squares strictly between a and b, 0 if they don't share a file, rank or diagonal
Bitboard getSquaresBetween(Square a, Square b);

#endif
