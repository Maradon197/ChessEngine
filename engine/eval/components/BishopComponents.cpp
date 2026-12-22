#include "ComponentFunctions.hpp"

#include "DataTypes.hpp"
#include "Bitboard.hpp"
#include "AttackTables.hpp"
#include "AttackDetector.hpp"
#include "EngineTypes.hpp"
#include "ComponentHelpers.hpp"


namespace {
	//bishops on b2 / g2 with the b3 / g3 pawn in front
	Bitboard fianchettoedBishops(const Position& pos, Color c) {
		const Bitboard squares = ch::relative(c, BB::oneSquareBB(ch::B2) | BB::oneSquareBB(ch::G2));
		return pos.pieces[c][BISHOP] & squares & BB::forward(!c, pos.pieces[c][PAWN]);
	}

	//own pawns on the same square color as this bishop
	Bitboard pawnsOnBishopColor(const Position& pos, Color c, Square bishop) {
		const bool is_light = BB::LIGHT_SQUARES & BB::oneSquareBB(bishop);
		return pos.pieces[c][PAWN] & (is_light ? BB::LIGHT_SQUARES : ~BB::LIGHT_SQUARES);
	}

	bool hasBishopPair(const Position& pos, Color c) {
		const Bitboard bishops = pos.pieces[c][BISHOP];
		return (bishops & BB::LIGHT_SQUARES) && (bishops & ~BB::LIGHT_SQUARES);
	}

	//both sides have exactly one bishop and they never meet
	bool areBishopsOpposite(const Position& pos) {
		const Bitboard white = pos.pieces[WHITE][BISHOP], black = pos.pieces[BLACK][BISHOP];
		return BB::popCount(white) == 1 && BB::popCount(black) == 1
			&& BB::popCount((white | black) & BB::LIGHT_SQUARES) == 1;
	}
}

namespace components {
	//@return: +50 per bishop on b2 / g2 with the b- / g-pawn on b3 / g3
	float fianchettoedBishopsScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return 50.0f * BB::popCount(fianchettoedBishops(ctx.pos, c));
		});
	}

	//@return: the fianchettoed bishops and the pawns in front of them
	EvidenceBitboards fianchettoedBishopsEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			const Bitboard bishops = fianchettoedBishops(ctx.pos, c);
			return bishops | BB::forward(c, bishops);
		});
	}

	//@return: per bishop: 12.5 * (own pawns on the other color - own pawns on its color), so a bishop pair cancels out
	float goodBadBishopScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			float score = 0.0f;
			Bitboard bishops = ctx.pos.pieces[c][BISHOP];
			while (bishops) {
				const int same_color = BB::popCount(pawnsOnBishopColor(ctx.pos, c, BB::popLSB(bishops)));
				const int other_color = BB::popCount(ctx.pos.pieces[c][PAWN]) - same_color;
				score += 12.5f * (other_color - same_color);
			}
			return score;
		});
	}

	//@return: the bishops and all own pawns on their color, empty for a side with exactly the bishop pair
	EvidenceBitboards goodBadBishopEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			Bitboard bishops = ctx.pos.pieces[c][BISHOP];
			if (BB::popCount(bishops) == 2 && hasBishopPair(ctx.pos, c)) return Bitboard{ 0 };	//cancels out
			Bitboard result = bishops;
			while (bishops) result |= pawnsOnBishopColor(ctx.pos, c, BB::popLSB(bishops));
			return result;
		});
	}

	//@return: +100 for a light and a dark squared bishop
	float bishopPairScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return hasBishopPair(ctx.pos, c) ? 100.0f : 0.0f;
		});
	}

	//@return: the bishop pairs
	EvidenceBitboards bishopPairEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return hasBishopPair(ctx.pos, c) ? ctx.pos.pieces[c][BISHOP] : Bitboard{ 0 };
		});
	}

	//@return: 100 if both sides have exactly one bishop, on opposite colors, else 0 (NOT signed: same value for both sides)
	float oppositeColorBishopsScore(const EvalContext& ctx) {
		return areBishopsOpposite(ctx.pos) ? 100.0f : 0.0f;
	}

	//@return: the two opposite color bishops
	EvidenceBitboards oppositeColorBishopsEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return areBishopsOpposite(ctx.pos) ? ctx.pos.pieces[c][BISHOP] : Bitboard{ 0 };
		});
	}

	//@return: per bishop: 7 * (safe squares - 6), safe = no own piece on it and not attacked by an enemy pawn
	float bishopMobilityScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			float score = 0.0f;
			Bitboard pieces = ctx.pos.pieces[c][BISHOP];
			while (pieces) score += 7.0f * (BB::popCount(ch::mobilitySquares(ctx.pos, c, BB::popLSB(pieces))) - 6);
			return score;
		});
	}

	//@return: the bishops and every safe square they can go to
	EvidenceBitboards bishopMobilityEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return ch::withMobility(ctx.pos, c, ctx.pos.pieces[c][BISHOP]);
		});
	}
}
