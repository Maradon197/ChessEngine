#ifndef INCLUDED__CHESS_ENGINE__COMPONENT_HELPERS_HPP
#define INCLUDED__CHESS_ENGINE__COMPONENT_HELPERS_HPP

#include <cstdlib>
#include <cstring>

#include "DataTypes.hpp"
#include "Bitboard.hpp"

namespace ch {
    enum : Square {
        A1, B1, C1, D1, E1, F1, G1, H1,
		A2, B2, C2, D2, E2, F2, G2, H2,
		A3, B3, C3, D3, E3, F3, G3, H3,
		A4, B4, C4, D4, E4, F4, G4, H4,
		A5, B5, C5, D5, E5, F5, G5, H5,
		A6, B6, C6, D6, E6, F6, G6, H6,
		A7, B7, C7, D7, E7, F7, G7, H7,
		A8, B8, C8, D8, E8, F8, G8, H8
    };

    constexpr int fileOf(Square sq) { return sq & 7; }
	constexpr int rankOf(Square sq) { return sq >> 3; }

    //file/rank bb: added to namespace BB

    constexpr Bitboard CENTER = (BB::oneSquareBB(D4) | BB::oneSquareBB(E4) |
                                 BB::oneSquareBB(D5) | BB::oneSquareBB(D5));
    //evtl. TODO:
    //kingside
    //queenside
    //light squares
    //dark squares
    

    constexpr Bitboard flipVertical(Bitboard x) {
		constexpr Bitboard k1 = 0x00FF00FF00FF00FFULL;
		constexpr Bitboard k2 = 0x0000FFFF0000FFFFULL;
		x = ((x >> 8) & k1) | ((x & k1) << 8);
		x = ((x >> 16) & k2) | ((x & k2) << 16);
		return (x >> 32) | (x << 32);
	}

    constexpr Bitboard relative(Color c, Bitboard whiteView) { return c == WHITE ? whiteView : flipVertical(whiteView); }
    constexpr int relRank(Color c, Square sq) { return c == WHITE ? rankOf(sq) : 7 - rankOf(sq); }

    template <typename F>
    float symmetric(const Position& pos, F&& side) {
        return clampCp(side(pos.side_to_move) - side(!(pos.side_to_move)));
    }
}

#endif //!INCLUDED__CHESS_ENGINE__COMPONENT_HELPERS_HPP