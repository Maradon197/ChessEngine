#include "PrincipleFunctions.hpp"

#include "DataTypes.hpp"
#include "EngineTypes.hpp"
#include "PrincipleHelpers.hpp"

namespace {
	using namespace ph;
	constexpr int OPENING_FULLMOVES = 12;

	//fewest moves color c needs to reach its current setup from the starting position
	int minimumMovesPlayed(const Position& pos, Color c) {
		int moves = 0;
		Bitboard pawns = pos.pieces[c][PAWN];
		while (pawns) {
			const int r = relRank(c, popLsb(pawns));	//1 = home
			if (r >= 2) moves += (r <= 3) ? 1 : r - 2;	//double push covers rank 4
		}
		moves += popCount(pos.pieces[c][KNIGHT] & ~relative(c, bb(B1) | bb(G1)));
		moves += popCount(pos.pieces[c][BISHOP] & ~relative(c, bb(C1) | bb(F1)));
		moves += popCount(pos.pieces[c][QUEEN] & ~relative(c, bb(D1)));

		const Bitboard king = pos.pieces[c][KING];
		const Bitboard rooks = pos.pieces[c][ROOK];
		Bitboard rookHomes = relative(c, bb(A1) | bb(H1));
		if ((king & relative(c, bb(G1))) && (rooks & relative(c, bb(F1))))
			rookHomes |= relative(c, bb(F1));	//castled short: one move for both
		else if ((king & relative(c, bb(C1))) && (rooks & relative(c, bb(D1))))
			rookHomes |= relative(c, bb(D1));	//castled long
		moves += (king & ~relative(c, bb(E1))) ? 1 : 0;
		moves += popCount(rooks & ~rookHomes);

		//every missing piece of either color stands for at least one move (moved away / captured)
		moves += 16 - popCount(pos.color_occupancy[c]);
		moves += 16 - popCount(pos.color_occupancy[!c]);
		return moves;
	}
	int movesPlayed(const Position& pos, Color c) {
		const int completed = pos.fullmove_counter - 1;	//counter increments after Black's move
		return c == WHITE ? completed + (pos.side_to_move == BLACK ? 1 : 0) : completed;
	}
}


namespace principles {
	float thisReturnsZeroPointFive(const EvalContext& ctx) {
		return 0.6f;	//comedy
	}

	float developKnightsBeforeBishops(const EvalContext& ctx) {
		const Position& pos = ctx.pos;

		if(pos.fullmove_counter > OPENING_FULLMOVES) return 0.0f;

		return symmetric(pos, [&](Color c) {
			//bad position: knights still home and bishops that have already been developed
			const int knightHomeSq = popCount(pos.pieces[c][KNIGHT] & relative(c, ( bb(B1) | bb(G1) )));
			const int bishopLeftSq = popCount(pos.pieces[c][BISHOP] & relative(c, ( bb(C1) | bb(F1) )));
			return -25.0f * knightHomeSq * bishopLeftSq;
		});
	}

	float dontMoveSamePieceTwice(const EvalContext& ctx) {
		return 0.0f; //TODO
	}

	float noEarlyQueenMoves(const EvalContext& ctx) {
		const Position& pos = ctx.pos;

		if(pos.fullmove_counter > OPENING_FULLMOVES - 3) return 0.0f;

		float score;
		return symmetric(pos, [&](Color c) {
			const Bitboard QueenBB = pos.pieces[c][QUEEN];
			if(!QueenBB || 							//Queen gone (bruh)
				(QueenBB & relative(c, bb(D1))) ||	//Queen home (good)
				popCount(QueenBB) > 1) {			//how the f*** did you??
				return 0.0f;
			}

			const int undeveloped_piece_count = popCount((pos.pieces[c][KNIGHT] | pos.pieces[c][BISHOP]) &
				relative(c, bb(B1) | bb(C1) | bb(F1) | bb(G1)));
			
			score = -12.0f * undeveloped_piece_count;

			if(QueenBB & relative(c, rankBB(4) | rankBB(5) | rankBB(6) | rankBB(7))) 
				score -= 22.0f;
			
			const AttackInfo ai = attackInfo(pos);

			
			const Bitboard harassers = ai.by[!c][PAWN] | ai.by[!c][KNIGHT] | ai.by[!c][BISHOP];

			if(QueenBB & harassers) return -30.0f;
			return score;
		});
	}

	float castleOftenEarly(const EvalContext& ctx) {
		return 0.0f; //TODO
	}

	float centralizeRooks(const EvalContext& ctx) {
		return 0.0f; //TODO
	}

	float unpinKnightsWithBishops(const EvalContext& ctx) {
		return 0.0f; //TODO
	}

	float fianchettoSquares(const EvalContext& ctx) {
		return 0.0f; //TODO
	}
}
