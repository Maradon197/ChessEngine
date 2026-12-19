#ifndef INCLUDED__CHESS_ENGINE__PRINCIPLE_HELPERS_HPP
#define INCLUDED__CHESS_ENGINE__PRINCIPLE_HELPERS_HPP

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>

#include "DataTypes.hpp"
#include "Bitboard.hpp"
#include "AttackTables.hpp"
#include "AttackDetector.hpp"
#include "EngineTypes.hpp"

//Shared helpers for all principle files
namespace ph {

	//---------------------------------------------------------------- squares & masks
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

	constexpr Bitboard bb(Square sq) { return Bitboard{ 1 } << sq; }

	constexpr Bitboard FILE_A = 0x0101010101010101ULL;
	constexpr Bitboard FILE_H = FILE_A << 7;
	constexpr Bitboard RANK_1 = 0xFFULL;
	constexpr Bitboard fileBB(int file) { return FILE_A << file; }
	constexpr Bitboard rankBB(int rank) { return RANK_1 << (8 * rank); }

	constexpr Bitboard CENTER = (fileBB(3) | fileBB(4)) & (rankBB(3) | rankBB(4));	//d4 e4 d5 e5
	constexpr Bitboard CENTER_FILES = fileBB(2) | fileBB(3) | fileBB(4) | fileBB(5);	//c-f
	constexpr Bitboard EXT_CENTER = CENTER_FILES & (rankBB(2) | rankBB(3) | rankBB(4) | rankBB(5));	//c3-f6
	constexpr Bitboard KINGSIDE = fileBB(5) | fileBB(6) | fileBB(7);	//f-h
	constexpr Bitboard QUEENSIDE = fileBB(0) | fileBB(1) | fileBB(2);	//a-c
	constexpr Bitboard LIGHT_SQUARES = 0x55AA55AA55AA55AAULL;	//b1, d1, ..., a2, c2, ... (a1 is dark)

	//rank 1 <-> rank 8
	constexpr Bitboard flipVertical(Bitboard x) {
		constexpr Bitboard k1 = 0x00FF00FF00FF00FFULL;
		constexpr Bitboard k2 = 0x0000FFFF0000FFFFULL;
		x = ((x >> 8) & k1) | ((x & k1) << 8);
		x = ((x >> 16) & k2) | ((x & k2) << 16);
		return (x >> 32) | (x << 32);
	}
	constexpr Bitboard relative(Color c, Bitboard whiteView) { return c == WHITE ? whiteView : flipVertical(whiteView); }

	constexpr int fileOf(Square sq) { return sq & 7; }
	constexpr int rankOf(Square sq) { return sq >> 3; }
	//0 = own back rank, 7 = promotion rank
	constexpr int relRank(Color c, Square sq) { return c == WHITE ? rankOf(sq) : 7 - rankOf(sq); }

	//---------------------------------------------------------------- set-wise shifts
	constexpr Bitboard north(Bitboard b) { return b << 8; }
	constexpr Bitboard south(Bitboard b) { return b >> 8; }
	constexpr Bitboard east(Bitboard b) { return (b & ~FILE_H) << 1; }	//towards the h-file
	constexpr Bitboard west(Bitboard b) { return (b & ~FILE_A) >> 1; }	//towards the a-file
	constexpr Bitboard forward(Color c, Bitboard b) { return c == WHITE ? north(b) : south(b); }
	constexpr Bitboard backward(Color c, Bitboard b) { return c == WHITE ? south(b) : north(b); }

	constexpr Bitboard pawnAttacks(Color c, Bitboard pawns) {
		const Bitboard f = forward(c, pawns);
		return east(f) | west(f);
	}
	
	constexpr Bitboard pawnDoubleAttacks(Color c, Bitboard pawns) {
		const Bitboard f = forward(c, pawns);
		return east(f) & west(f);
	}

	//---------------------------------------------------------------- fills & spans
	constexpr Bitboard northFill(Bitboard b) { b |= b << 8; b |= b << 16; b |= b << 32; return b; }
	constexpr Bitboard southFill(Bitboard b) { b |= b >> 8; b |= b >> 16; b |= b >> 32; return b; }
	constexpr Bitboard fileFill(Bitboard b) { return northFill(b) | southFill(b); }
	//squares strictly in front of / behind the given pieces (same file)
	constexpr Bitboard frontSpan(Color c, Bitboard b) { return c == WHITE ? northFill(north(b)) : southFill(south(b)); }
	constexpr Bitboard rearSpan(Color c, Bitboard b) { return frontSpan(!c, b); }
	//every square these pawns could EVER attack while marching forward
	constexpr Bitboard attackSpan(Color c, Bitboard pawns) {
		const Bitboard f = frontSpan(c, pawns);
		return east(f) | west(f);
	}
	constexpr Bitboard adjacentFiles(Bitboard b) { return fileFill(east(b) | west(b)); }

	//---------------------------------------------------------------- pawn structure sets
	inline Bitboard passedPawns(const Position& pos, Color c) {
		const Bitboard enemy = pos.pieces[!c][PAWN];
		//squares where an enemy pawn could block or capture on its way down
		const Bitboard guarded = frontSpan(!c, enemy) | attackSpan(!c, enemy);
		return pos.pieces[c][PAWN] & ~guarded;
	}
	inline Bitboard isolatedPawns(const Position& pos, Color c) {
		const Bitboard pawns = pos.pieces[c][PAWN];
		return pawns & ~adjacentFiles(pawns);
	}
	//all pawns standing on a file with at least one more own pawn
	inline Bitboard doubledPawns(const Position& pos, Color c) {
		const Bitboard pawns = pos.pieces[c][PAWN];
		return pawns & (frontSpan(c, pawns) | rearSpan(c, pawns));
	}
	//stop square attacked by an enemy pawn and no own pawn can ever come to support it
	inline Bitboard backwardPawns(const Position& pos, Color c) {
		const Bitboard pawns = pos.pieces[c][PAWN];
		const Bitboard stops = forward(c, pawns) & ~attackSpan(c, pawns) & pawnAttacks(!c, pos.pieces[!c][PAWN]);
		return backward(c, stops) & pawns;
	}
	//"base" of a chain: defends another own pawn but is not defended itself
	inline Bitboard chainBases(const Position& pos, Color c) {
		const Bitboard pawns = pos.pieces[c][PAWN];
		const Bitboard defended = pawns & pawnAttacks(c, pawns);
		//defenders of X stand on the squares a pawn on X would attack BACKWARDS
		const Bitboard defenders = pawns & pawnAttacks(!c, defended);
		return defenders & ~defended;
	}

	//---------------------------------------------------------------- tables
	struct LineTables {
		Bitboard between[64][64]{};	//squares strictly between a and b (0 if not on one line)
		Bitboard diag[64]{};		//bishop rays
		Bitboard orth[64]{};		//rook rays
	};
	constexpr LineTables makeLineTables() {
		LineTables t{};
		constexpr int dirs[8][2] = { {1,0},{-1,0},{0,1},{0,-1},{1,1},{-1,1},{1,-1},{-1,-1} };	//dizzy yet?
		for (int sq = 0; sq < 64; ++sq) {
			for (int d = 0; d < 8; ++d) {
				Bitboard path = 0;
				int f = sq % 8 + dirs[d][0], r = sq / 8 + dirs[d][1];
				while (f >= 0 && f < 8 && r >= 0 && r < 8) {
					const int to = r * 8 + f;
					t.between[sq][to] = path;
					if (d < 4) t.orth[sq] |= Bitboard{ 1 } << to;
					else t.diag[sq] |= Bitboard{ 1 } << to;
					path |= Bitboard{ 1 } << to;
					f += dirs[d][0];
					r += dirs[d][1];
				}
			}
		}
		return t;
	}
	inline constexpr LineTables LINES = makeLineTables();
	inline Bitboard between(Square a, Square b) { return LINES.between[a][b]; }

	constexpr int chebyshev(Square a, Square b) {
		const int df = fileOf(a) > fileOf(b) ? fileOf(a) - fileOf(b) : fileOf(b) - fileOf(a);
		const int dr = rankOf(a) > rankOf(b) ? rankOf(a) - rankOf(b) : rankOf(b) - rankOf(a);
		return df > dr ? df : dr;
	}
	//0 on d4/e4/d5/e5 ... 6 in the corners
	constexpr int centerDistance(Square sq) {
		const int f = fileOf(sq), r = rankOf(sq);
		return (f < 4 ? 3 - f : f - 4) + (r < 4 ? 3 - r : r - 4);
	}

	//---------------------------------------------------------------- small util
	inline Square popLsb(Bitboard& b) {
		const Square sq = BB::getSquareFromOneSquareBitboard(b);
		b &= b - 1;
		return sq;
	}
	inline int popCount(Bitboard b) { return BB::popCount(b); }
	inline Square kingSquare(const Position& pos, Color c) {
		return BB::getSquareFromOneSquareBitboard(pos.pieces[c][KING]);
	}
	inline float clampCp(float v) { return std::clamp(v, -100.0f, 100.0f); }

	constexpr int PIECE_VALUE[6] = { 100, 320, 330, 500, 900, 20000 };
	constexpr int PHASE_WEIGHT[6] = { 0, 1, 1, 2, 4, 0 };
	//24 = all pieces on board, 0 = pawns and kings only
	inline int gamePhase(const Position& pos) {
		int phase = 0;
		for (int t = KNIGHT; t <= QUEEN; ++t)
			phase += PHASE_WEIGHT[t] * popCount(pos.pieces[WHITE][t] | pos.pieces[BLACK][t]);
		return std::min(phase, 24);
	}
	inline PieceType pieceTypeAt(const Position& pos, Color c, Square sq) {
		for (int t = PAWN; t <= KING; ++t)
			if (pos.pieces[c][t] & bb(sq)) return static_cast<PieceType>(t);
		return NONE;
	}
	inline int castlingRightsOf(const Position& pos, Color c) {
		return (pos.castling_rights >> (c == WHITE ? 0 : 2)) & 0b11;	//bit 0 long, bit 1 short
	}

	inline Bitboard pieceAttacks(PieceType t, Color c, Square sq, Bitboard occ) {
		switch (t) {
		case PAWN:   return getPawnAttacks(c, sq);
		case KNIGHT: return getKnightAttacks(sq);
		case BISHOP: return getBishopAttacks(sq, 0, occ);
		case ROOK:   return getRookAttacks(sq, 0, occ);
		case QUEEN:  return getQueenAttacks(sq, 0, occ);
		case KING:   return getKingAttacks(sq);
		default:     return 0;
		}
	}

	//---------------------------------------------------------------- attack info (computed once per position)
	struct AttackInfo {
		Bitboard by[2][6]{};		//union of control attacks per color and piece type
		Bitboard all[2]{};			//everything a color attacks
		Bitboard twice[2]{};		//squares attacked at least twice by a color
		Bitboard kingZone[2]{};		//king square + neighbours + one more rank towards the enemy
	};
	inline AttackInfo computeAttackInfo(const Position& pos) {
		AttackInfo ai{};
		const Bitboard occ = pos.total_occupancy;
		for (int ci = WHITE; ci <= BLACK; ++ci) {
			const Color c = static_cast<Color>(ci);
			//pawns set-wise
			const Bitboard pawns = pos.pieces[c][PAWN];
			ai.by[c][PAWN] = pawnAttacks(c, pawns);
			ai.twice[c] = pawnDoubleAttacks(c, pawns);
			ai.all[c] = ai.by[c][PAWN];
			//pieces one by one
			for (int t = KNIGHT; t <= KING; ++t) {
				Bitboard pcs = pos.pieces[c][t];
				while (pcs) {
					const Bitboard a = pieceAttacks(static_cast<PieceType>(t), c, popLsb(pcs), occ);
					ai.by[c][t] |= a;
					ai.twice[c] |= ai.all[c] & a;
					ai.all[c] |= a;
				}
			}
			const Square k = kingSquare(pos, c);
			const Bitboard ring = getKingAttacks(k) | bb(k);
			ai.kingZone[c] = ring | forward(c, ring);
		}
		return ai;
	}
	inline bool samePosition(const Position& a, const Position& b) {
		return std::memcmp(a.pieces, b.pieces, sizeof(a.pieces)) == 0 && a.side_to_move == b.side_to_move;
	}
	//One-slot cache: evaluateAll() calls principles on the SAME position
	inline const AttackInfo& attackInfo(const Position& pos) {
		thread_local Position cachedPos{};
		thread_local AttackInfo cached{};
		thread_local bool valid = false;
		if (!valid || !samePosition(pos, cachedPos)) {
			cached = computeAttackInfo(pos);
			cachedPos = pos;
			valid = true;
		}
		return cached;
	}

	//---------------------------------------------------------------- pins / x-rays
	//Calls f(sniper, pinned, target) for every line sniper -> pinned -> target where the
	//pinned piece is the ONLY piece in between. Colors of pinned are up to the caller.
	template <typename F>
	void forEachPin(const Position& pos, Color sniperColor, Bitboard targets, F&& f) {
		const Bitboard* s = pos.pieces[sniperColor];
		while (targets) {
			const Square t = popLsb(targets);
			Bitboard snipers = (LINES.diag[t] & (s[BISHOP] | s[QUEEN])) | (LINES.orth[t] & (s[ROOK] | s[QUEEN]));
			while (snipers) {
				const Square sn = popLsb(snipers);
				const Bitboard blockers = between(sn, t) & pos.total_occupancy;
				if (blockers && !(blockers & (blockers - 1)))	//exactly one blocker
					f(sn, BB::getSquareFromOneSquareBitboard(blockers), t);
			}
		}
	}

	//Evaluate the same side-function for both colors: result is from the side to move's view.
	template <typename F>
	float symmetric(const Position& pos, F&& side) {
		const Color us = pos.side_to_move;
		return clampCp(side(us) - side(!us));
	}
}

#endif //!INCLUDED__CHESS_ENGINE__PRINCIPLE_HELPERS_HPP
