#ifndef INCLUDED__CHESS_ENGINE__COMPONENT_HELPERS_HPP
#define INCLUDED__CHESS_ENGINE__COMPONENT_HELPERS_HPP

#include <algorithm>
#include <array>

#include "DataTypes.hpp"
#include "Bitboard.hpp"
#include "AttackTables.hpp"
#include "AttackDetector.hpp"
#include "PseudoLegalMoveGenerator.hpp"

#include "EngineTypes.hpp"
#include "Evaluator.hpp"

//Only things that are about components. General board / attack functions live in the core
//(BB::, AttackTables, AttackDetector)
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

	constexpr Bitboard CENTER = (BB::oneSquareBB(D4) | BB::oneSquareBB(E4) |
								 BB::oneSquareBB(D5) | BB::oneSquareBB(E5));

	//---------------------------------------------------------------- seen from one color
	constexpr Bitboard flipVertical(Bitboard x) {
		constexpr Bitboard k1 = 0x00FF00FF00FF00FFULL;
		constexpr Bitboard k2 = 0x0000FFFF0000FFFFULL;
		x = ((x >> 8) & k1) | ((x & k1) << 8);
		x = ((x >> 16) & k2) | ((x & k2) << 16);
		return (x >> 32) | (x << 32);
	}

	constexpr Bitboard relative(Color c, Bitboard whiteView) { return c == WHITE ? whiteView : flipVertical(whiteView); }
	//0 = own back rank, 7 = promotion rank
	constexpr int relRank(Color c, Square sq) { return c == WHITE ? BB::getRank(sq) : 7 - BB::getRank(sq); }

	//---------------------------------------------------------------- score & evidence
	inline float clampCp(float v) { return std::clamp(v, -100.0f, 100.0f); }

	//score: side(c) is how good the component is for color c, the result is from the side to move's view
	template <typename F>
	float symmetric(const Position& pos, F&& side) {
		return clampCp(side(pos.side_to_move) - side(!(pos.side_to_move)));
	}

	//evidence: side(c) returns ALL squares that explain color c's part of the score.
	//Sorted by who stands there: own pieces -> ownSquares, enemy pieces -> enemySquares,
	//empty squares -> the color c whose part they belong to
	template <typename F>
	EvidenceBitboards evidence(const Position& pos, F&& side) {
		const Color us = pos.side_to_move;
		const Bitboard our_part = side(us);
		const Bitboard their_part = side(!us);

		EvidenceBitboards result{};
		result.ownSquares = (our_part & ~pos.color_occupancy[!us]) | (their_part & pos.color_occupancy[us]);
		result.enemySquares = (their_part & ~pos.color_occupancy[us]) | (our_part & pos.color_occupancy[!us]);
		return result;
	}

	//raw values: side(c) returns color c's counts as std::array<int, N>
	template <typename F>
	RawValues rawValues(const Position& pos, F&& side) {
		const auto own = side(pos.side_to_move);
		const auto enemy = side(!(pos.side_to_move));
		static_assert(own.size() <= MAX_RAW_VALUES);

		RawValues result;
		result.count = own.size();
		std::copy(own.begin(), own.end(), result.own.begin());
		std::copy(enemy.begin(), enemy.end(), result.enemy.begin());
		return result;
	}

	//adds every pseudo-legal move of both colors where isEvidence(c, from, to) is true
	template <typename F>
	void addMoves(EvidenceBitboards& result, const Position& pos, F&& isEvidence) {
		for (const Color c : { WHITE, BLACK }) {
			Position view = pos;
			view.side_to_move = c;
			if (c != pos.side_to_move) view.ep_square = NO_SQUARE;

			const MoveList moves = getPseudoLegalMovesInPosition(view);
			MoveList& target = c == pos.side_to_move ? result.ownMoves : result.enemyMoves;
			for (std::size_t i = 0; i < moves.count; ++i) {
				const Move m = moves.moves[i];
				if (isEvidence(c, static_cast<Square>(m & 0x3F), static_cast<Square>((m >> 6) & 0x3F)))
					target.moves[target.count++] = m;
			}
		}
	}

	//---------------------------------------------------------------- pieces
	//the king is worth more than everything else here (Evaluator::MATERIAL has him at 0)
	constexpr int valueOf(PieceType type) { return type == KING ? 20000 : Evaluator::MATERIAL[type]; }

	inline PieceType pieceTypeAt(const Position& pos, Square sq) {
		for (int type = PAWN; type <= KING; ++type)
			if ((pos.pieces[WHITE][type] | pos.pieces[BLACK][type]) & BB::oneSquareBB(sq))
				return static_cast<PieceType>(type);
		return NONE;
	}

	//knights, bishops, rooks and queens
	inline Bitboard officers(const Position& pos, Color c) {
		return pos.color_occupancy[c] & ~(pos.pieces[c][PAWN] | pos.pieces[c][KING]);
	}

	//how many of these pieces are c's knights, bishops, rooks and queens
	inline std::array<int, 4> countOfficers(const Position& pos, Color c, Bitboard pieces) {
		return { BB::popCount(pieces & pos.pieces[c][KNIGHT]), BB::popCount(pieces & pos.pieces[c][BISHOP]),
			BB::popCount(pieces & pos.pieces[c][ROOK]), BB::popCount(pieces & pos.pieces[c][QUEEN]) };
	}

	inline Bitboard attacksFrom(const Position& pos, Color c, Square sq) {
		return getPieceAttacks(pieceTypeAt(pos, sq), c, sq, pos.total_occupancy);
	}

	//squares the piece on sq can go to without standing on an own piece or getting hit by a pawn
	inline Bitboard mobilitySquares(const Position& pos, Color c, Square sq) {
		return attacksFrom(pos, c, sq) & ~pos.color_occupancy[c] & ~getAllPawnAttacks(!c, pos.pieces[!c][PAWN]);
	}

	//number of pieces, their safe squares together, safe squares of the least mobile one
	inline std::array<int, 3> countMobility(const Position& pos, Color c, Bitboard pieces) {
		std::array<int, 3> result{ BB::popCount(pieces), 0, pieces ? 64 : 0 };
		while (pieces) {
			const int squares = BB::popCount(mobilitySquares(pos, c, BB::popLSB(pieces)));
			result[1] += squares;
			result[2] = std::min(result[2], squares);
		}
		return result;
	}

	//those pieces plus every mobility square they have
	inline Bitboard withMobility(const Position& pos, Color c, Bitboard pieces) {
		Bitboard result = pieces;
		while (pieces) result |= mobilitySquares(pos, c, BB::popLSB(pieces));
		return result;
	}

	//---------------------------------------------------------------- king
	inline Square kingSquare(const Position& pos, Color c) {
		return BB::getSquareFromOneSquareBitboard(pos.pieces[c][KING]);
	}
	inline Bitboard kingRing(const Position& pos, Color c) { return getKingAttacks(kingSquare(pos, c)); }

	//the king's file and both neighbours
	inline Bitboard kingFiles(const Position& pos, Color c) {
		return BB::fileFill(pos.pieces[c][KING] | BB::sideways(pos.pieces[c][KING]));
	}

	//---------------------------------------------------------------- pawns
	//every square these pawns attack now or could attack after marching forward
	inline Bitboard pawnAttackSpan(Color c, Bitboard pawns) { return BB::sideways(BB::frontSpan(c, pawns)); }

	//no enemy pawn can block or capture it on its way, only the front one of doubled pawns
	inline Bitboard passedPawns(const Position& pos, Color c) {
		const Bitboard pawns = pos.pieces[c][PAWN];
		const Bitboard enemy = pos.pieces[!c][PAWN];
		return pawns & ~BB::frontSpan(!c, enemy) & ~pawnAttackSpan(!c, enemy) & ~BB::rearSpan(c, pawns);
	}

	inline Bitboard isolatedPawns(const Position& pos, Color c) {
		const Bitboard pawns = pos.pieces[c][PAWN];
		return pawns & ~BB::sideways(BB::fileFill(pawns));
	}

	//neighbours are all ahead, not on the a/h-file, and an enemy pawn guards the square in front
	inline Bitboard backwardPawns(const Position& pos, Color c) {
		const Bitboard pawns = pos.pieces[c][PAWN];
		const Bitboard stuck = BB::forward(c, pawns)
			& ~pawnAttackSpan(c, pawns)
			& getAllPawnAttacks(!c, pos.pieces[!c][PAWN]);
		return BB::forward(!c, stuck) & pawns & ~isolatedPawns(pos, c) & ~(BB::fileBB(0) | BB::fileBB(7));
	}

	//defended by an own pawn or defending one
	inline Bitboard chainPawns(const Position& pos, Color c) {
		const Bitboard pawns = pos.pieces[c][PAWN];
		return pawns & (getAllPawnAttacks(c, pawns) | getAllPawnAttacks(!c, pawns));
	}

	//4th-6th rank, defended by an own pawn, no enemy pawn can ever attack it, no pawn on it
	inline Bitboard outpostSquares(const Position& pos, Color c) {
		const Bitboard ranks = relative(c, BB::rankBB(3) | BB::rankBB(4) | BB::rankBB(5));
		return ranks & getAllPawnAttacks(c, pos.pieces[c][PAWN])
			& ~pawnAttackSpan(!c, pos.pieces[!c][PAWN])
			& ~(pos.pieces[WHITE][PAWN] | pos.pieces[BLACK][PAWN]);
	}

	//---------------------------------------------------------------- lines
	//Calls f(slider, blocker, target) for every c slider that looks through EXACTLY one piece
	//at an enemy rook, queen or king that is worth more than the slider
	template <typename F>
	void forEachLineThroughOnePiece(const Position& pos, Color c, F&& f) {
		const Bitboard* own = pos.pieces[c];
		Bitboard targets = pos.pieces[!c][ROOK] | pos.pieces[!c][QUEEN] | pos.pieces[!c][KING];
		while (targets) {
			const Square target = BB::popLSB(targets);
			Bitboard sliders = (BB::getDiagonalMask(target) & (own[BISHOP] | own[QUEEN]))
				| (BB::getFileRankMask(target) & (own[ROOK] | own[QUEEN]));
			while (sliders) {
				const Square slider = BB::popLSB(sliders);
				const Bitboard blockers = getSquaresBetween(slider, target) & pos.total_occupancy;
				if (BB::popCount(blockers) == 1 && valueOf(pieceTypeAt(pos, target)) > valueOf(pieceTypeAt(pos, slider)))
					f(slider, BB::getSquareFromOneSquareBitboard(blockers), target);
			}
		}
	}

	//the enemy piece in between is worth less than the one behind it (otherwise: x-ray)
	inline bool isPin(const Position& pos, Color c, Square blocker, Square target) {
		return (pos.color_occupancy[!c] & BB::oneSquareBB(blocker))
			&& valueOf(pieceTypeAt(pos, blocker)) < valueOf(pieceTypeAt(pos, target));
	}
}

#endif //!INCLUDED__CHESS_ENGINE__COMPONENT_HELPERS_HPP
