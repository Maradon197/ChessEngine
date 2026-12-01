#include "PrincipleFunctions.hpp"

#include "DataTypes.hpp"
#include "EngineTypes.hpp"
#include "PrincipleHelpers.hpp"

namespace {
	using namespace ph;
	constexpr int OPENING_FULLMOVES = 12;
	constexpr int ENDGAME_GAMEPHASE_COUNT = 10;

	//fewest moves color c needs to reach its current setup from the starting position
	int minimumMovesPlayed(const Position& pos, Color c) {
		int moves = 0;
		Bitboard pawns = pos.pieces[c][PAWN];
		while (pawns) {
			const int r = relRank(c, popLsb(pawns));
			if (r >= 2) moves += (r <= 3) ? 1 : r - 2;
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

	//Idea: use piece home square masks
	float developKnightsBeforeBishops(const EvalContext& ctx) {
		const Position& pos = ctx.pos;

		if(pos.fullmove_counter > OPENING_FULLMOVES) return 0.0f;

		return symmetric(pos, [&](Color c) {
			//bad position: knights still home and bishops that have already been developed
			const int knightHomeSq = popCount(pos.pieces[c][KNIGHT] & relative(c, ( bb(B1) | bb(G1) )));
			const int bishopLeftSq = popCount(pos.pieces[c][BISHOP] & ~relative(c, ( bb(C1) | bb(F1) )));
			return -25.0f * knightHomeSq * bishopLeftSq;
		});
	}

	//Idea: compare minimum setup moves from start to fullmove counter (potentially breaking mirror tests?)
	float dontMoveSamePieceTwice(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		if(pos.fullmove_counter > OPENING_FULLMOVES) return 0.0f;

		return symmetric(pos, [&](Color c) {
			const int tempo_delta = std::max(0, movesPlayed(pos, c) - minimumMovesPlayed(pos, c));
			return std::max(-30.0f * tempo_delta, -100.0f);
		});
	}

	//Idea: use home square masks if queen not home
	float noEarlyQueenMoves(const EvalContext& ctx) {
		const Position& pos = ctx.pos;

		if(pos.fullmove_counter > OPENING_FULLMOVES - 3) return 0.0f;

		return symmetric(pos, [&](Color c) {
			const Bitboard QueenBB = pos.pieces[c][QUEEN];
			if(!QueenBB || 							//Queen gone (bruh)
				(QueenBB & relative(c, bb(D1))) ||	//Queen home (good)
				popCount(QueenBB) > 1) {			//how the f*** did you??
				return 0.0f;
			}

			const int undeveloped_piece_count = popCount((pos.pieces[c][KNIGHT] | pos.pieces[c][BISHOP]) &
				relative(c, bb(B1) | bb(C1) | bb(F1) | bb(G1)));
			
			float score = -12.0f * undeveloped_piece_count;

			if(QueenBB & relative(c, rankBB(4) | rankBB(5) | rankBB(6) | rankBB(7))) 
				score -= 22.0f;
			
			const AttackInfo& ai = attackInfo(pos);

			
			const Bitboard harassers = ai.by[!c][PAWN] | ai.by[!c][KNIGHT] | ai.by[!c][BISHOP];

			if(QueenBB & harassers) score -= 30.0f;
			return score;
		});
	}

	//Idea: reward for castled king, nudge the longer uncastled, boot into hell for losing the castling right
	float castleOftenEarly(const EvalContext& ctx) {
		const Position& pos = ctx.pos;

		if(gamePhase(pos) < ENDGAME_GAMEPHASE_COUNT) return 0.0f;

		return symmetric(pos, [&](Color c) {
			const Square k = kingSquare(pos, c);
			const Bitboard rooks = pos.pieces[c][ROOK];
			const bool castled = relRank(c, k) == 0 &&
				( (fileOf(k) >= 6 && !(rooks & relative(c, bb(H1)))) || (fileOf(k) <= 2 && !(rooks & relative(c, bb(A1)))) );

			if(castled) return 55.0f;
			if(castlingRightsOf(pos, c) == 0) return -100.0f;

			return std::max(-15.0f * std::max(0, pos.fullmove_counter - 7), -90.0f);
		});
	}

	//Idea: PST squares + big bonus if rooks see each other on first rank
	float centralizeRooks(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		if(gamePhase(pos) < ENDGAME_GAMEPHASE_COUNT) return 0.0f;

		return symmetric(pos, [&](Color c) {
			constexpr float CENTER_BONUS_PST[8] = { 
				0.0f, 5.0f, 10.0f, 17.5f, 17.5f, 10.0f, 15.0f, 0.0f //halved values from my own tables in the [legacy?] PST position evaluator
			};																	//(which have proven to work well)

			const Bitboard rooks = pos.pieces[c][ROOK];
			Bitboard non_const_rooks = rooks;

			float score = 0.0f;
			while(non_const_rooks) {
				const Square sq = popLsb(non_const_rooks);
				score += CENTER_BONUS_PST[fileOf(sq)];
				if(relRank(c, sq) == 0 && getRookAttacks(sq, 0, pos.total_occupancy) & rooks & ~bb(sq))
					score += 25.0f; //this is actually +50 because both rooks count it (or none)
			}
			return score;
		});
	}

	//Idea: bad if a knight is the only piece between a sniper and our K/Q, good if our bishop stepped in behind it
	float unpinKnightsWithBishops(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		const AttackInfo& ai = attackInfo(pos);

		return symmetric(pos, [&](Color c) {
			const Bitboard knights = pos.pieces[c][KNIGHT];
			const Bitboard bishops = pos.pieces[c][BISHOP];
			const Bitboard targets = pos.pieces[c][KING] | pos.pieces[c][QUEEN];
			const Square king = kingSquare(pos, c);
			float score = 0.0f;

			forEachPin(pos, !c, targets, [&](Square sniper, Square pinned, Square target) {
				if(!(knights & bb(pinned))) return;
				if(target != king && PIECE_VALUE[pieceTypeAt(pos, !c, sniper)] >= PIECE_VALUE[QUEEN]) return;
				score -= 30.0f;
				if(ai.by[c][BISHOP] & bb(sniper)) score += 15.0f;
			});

			Bitboard non_const_targets = targets;
			while(non_const_targets) {
				const Square target = popLsb(non_const_targets);
				Bitboard snipers = (LINES.diag[target] & (pos.pieces[!c][BISHOP] | pos.pieces[!c][QUEEN]))
					| (LINES.orth[target] & (pos.pieces[!c][ROOK] | pos.pieces[!c][QUEEN]));
				while(snipers) {
					const Bitboard blockers = between(popLsb(snipers), target) & pos.total_occupancy;
					if(popCount(blockers) != 2 || !(blockers & knights) || !(blockers & bishops)) continue;
					const Square knight_sq = BB::getSquareFromOneSquareBitboard(blockers & knights);
					if(between(knight_sq, target) & blockers & bishops) score += 30.0f;
				}
			}
			return score;
		});
	}

	//Idea: g3/b3 pawn + bishop on g2/b2 is great, bishop still home is fine, bishop of that color gone means holes
	float fianchettoSquares(const EvalContext& ctx) {
		const Position& pos = ctx.pos;

		return symmetric(pos, [&](Color c) {
			struct Wing { Square fianchetto, pawn, home; };
			constexpr Wing WINGS[2] = { { G2, G3, F1 }, { B2, B3, C1 } };
			const Bitboard bishops = pos.pieces[c][BISHOP];
			float score = 0.0f;

			for(const Wing& w : WINGS) {
				const Bitboard fianchetto_sq = relative(c, bb(w.fianchetto));
				if(!(pos.pieces[c][PAWN] & relative(c, bb(w.pawn)))) continue;
				const Bitboard color_mask = (fianchetto_sq & LIGHT_SQUARES) ? LIGHT_SQUARES : ~LIGHT_SQUARES;

				if(bishops & fianchetto_sq) {
					score += 30.0f;
					const Square b = BB::getSquareFromOneSquareBitboard(fianchetto_sq);
					if(getBishopAttacks(b, 0, pos.total_occupancy) & CENTER) score += 10.0f;
				}
				else if(bishops & relative(c, bb(w.home))) score += 10.0f;
				else if(!(bishops & color_mask)) score -= 30.0f;
			}
			return score;
		});
	}
}
