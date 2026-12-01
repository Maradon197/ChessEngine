#include "PrincipleFunctions.hpp"

#include "DataTypes.hpp"
#include "EngineTypes.hpp"
#include "PrincipleHelpers.hpp"

namespace {
	using namespace ph;

	constexpr float THREAT[3][6] = {
		{ 0, 25, 25, 35, 50, 0 },
		{ 0,  0,  0, 30, 40, 0 },
		{ 0,  0,  0,  0, 35, 0 },
	};

	float threatsBy(const Position& pos, const AttackInfo& ai, Color c) {
		const Bitboard attacker_classes[3] = { ai.by[c][PAWN], ai.by[c][KNIGHT] | ai.by[c][BISHOP], ai.by[c][ROOK] };
		float score = 0.0f;

		for(int a = 0; a < 3; ++a)
			for(int v = KNIGHT; v <= QUEEN; ++v)
				score += THREAT[a][v] * popCount(attacker_classes[a] & pos.pieces[!c][v]);

		Bitboard hanging = ai.all[c] & ~ai.all[!c] & pos.color_occupancy[!c] & ~pos.pieces[!c][KING];
		while(hanging) score += PIECE_VALUE[pieceTypeAt(pos, !c, popLsb(hanging))] / 20.0f;
		return score;
	}

	int piecesHitting(const Position& pos, Color c, Bitboard zone) {
		int count = 0;
		for(int t = KNIGHT; t <= QUEEN; ++t) {
			Bitboard pieces = pos.pieces[c][t];
			while(pieces)
				if(pieceAttacks(static_cast<PieceType>(t), c, popLsb(pieces), pos.total_occupancy) & zone) ++count;
		}
		return count;
	}

	enum class Castling { SAME_SIDE, OPPOSITE_SIDE, OTHER };
	Castling castlingSituation(const Position& pos) {
		const auto wing = [](int f) { return f >= 5 ? 1 : f <= 2 ? -1 : 0; };
		const int w = wing(fileOf(kingSquare(pos, WHITE)));
		const int b = wing(fileOf(kingSquare(pos, BLACK)));
		if(w == 0 || b == 0) return Castling::OTHER;
		return w == b ? Castling::SAME_SIDE : Castling::OPPOSITE_SIDE;
	}

	int stormAdvance(const Position& pos, Color c) {
		const int enemy_king_file = fileOf(kingSquare(pos, !c));
		Bitboard files = 0;
		for(int f = std::max(0, enemy_king_file - 1); f <= std::min(7, enemy_king_file + 1); ++f) files |= fileBB(f);

		Bitboard stormers = pos.pieces[c][PAWN] & files;
		int advance = 0;
		while(stormers) advance += std::max(0, relRank(c, popLsb(stormers)) - 1);
		return advance;
	}
}


namespace principles {
	//Idea: MVV/LVA-weighted threats + hanging pieces, ours count double since we move next
	float createThreats(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		const AttackInfo& ai = attackInfo(pos);
		const Color us = pos.side_to_move;

		return clampCp(threatsBy(pos, ai, us) - 0.5f * threatsBy(pos, ai, !us));
	}

	//Idea: the side to move losing tempo = how forced its next move is (check, pieces hit by cheaper units)
	float tempoWinningMoves(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		const AttackInfo& ai = attackInfo(pos);
		const Color us = pos.side_to_move;

		const Bitboard our_pieces = pos.pieces[us][KNIGHT] | pos.pieces[us][BISHOP] | pos.pieces[us][ROOK] | pos.pieces[us][QUEEN];
		const Bitboard our_heavies = pos.pieces[us][ROOK] | pos.pieces[us][QUEEN];
		float forced = 0.0f;

		if(pos.pieces[us][KING] & ai.all[!us]) forced += 50.0f;
		forced += 20.0f * popCount(ai.by[!us][PAWN] & our_pieces);
		forced += 15.0f * popCount((ai.by[!us][KNIGHT] | ai.by[!us][BISHOP]) & our_heavies);
		forced += 15.0f * popCount(ai.by[!us][ROOK] & pos.pieces[us][QUEEN]);
		return clampCp(0.0f - forced);
	}

	//Idea: distinct N/B/R/Q hitting the enemy king zone vs their defenders, pays from +2
	float ruleOfPlusTwo(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		const AttackInfo& ai = attackInfo(pos);

		return symmetric(pos, [&](Color c) {
			const int delta = piecesHitting(pos, c, ai.kingZone[!c]) - piecesHitting(pos, !c, ai.kingZone[!c]);
			if(delta >= 2) return 40.0f + 15.0f * (delta - 2);
			return delta == 1 ? 10.0f : 0.0f;
		});
	}

	//Idea: king tropism, pieces within distance 3 of the enemy king weighted by type
	float keepAttackers(const EvalContext& ctx) {
		const Position& pos = ctx.pos;

		return symmetric(pos, [&](Color c) {
			constexpr float WEIGHT[6] = { 0, 6, 4, 5, 10, 0 };
			const Square enemy_king = kingSquare(pos, !c);
			float score = 0.0f;

			for(int t = KNIGHT; t <= QUEEN; ++t) {
				Bitboard pieces = pos.pieces[c][t];
				while(pieces) {
					const int d = chebyshev(popLsb(pieces), enemy_king);
					if(d <= 3) score += WEIGHT[t] * (4 - d);
				}
			}
			return score;
		});
	}

	//Idea: squares in the enemy king zone we attack twice or more
	float coordinateAttackers(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		const AttackInfo& ai = attackInfo(pos);

		return symmetric(pos, [&](Color c) {
			const Bitboard zone = ai.kingZone[!c];
			return 12.0f * popCount(ai.twice[c] & zone) + 3.0f * popCount(ai.all[c] & zone);
		});
	}

	//Idea: same-side castling, the attacking side profits from head-on locked c-f pawns
	float lockDownCenter(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		if(castlingSituation(pos) != Castling::SAME_SIDE) return 0.0f;

		const AttackInfo& ai = attackInfo(pos);
		const int locked = popCount(pos.pieces[WHITE][PAWN] & south(pos.pieces[BLACK][PAWN]) & CENTER_FILES);

		return symmetric(pos, [&](Color c) {
			const int attack = stormAdvance(pos, c) + 2 * piecesHitting(pos, c, ai.kingZone[!c]);
			const int counter = stormAdvance(pos, !c) + 2 * piecesHitting(pos, !c, ai.kingZone[c]);
			if(attack <= counter) return 0.0f;

			const int enemy_central = popCount(ai.all[!c] & CENTER & ~ai.by[!c][PAWN]);
			return 20.0f * locked - 3.0f * enemy_central;
		});
	}

	//Idea: opposite-side castling, pawn storm on the enemy king amplified by an open center
	float openUpCenter(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		if(castlingSituation(pos) != Castling::OPPOSITE_SIDE) return 0.0f;

		const Bitboard center_pawns = (pos.pieces[WHITE][PAWN] | pos.pieces[BLACK][PAWN]) & (fileBB(3) | fileBB(4));
		const float openness = (4 - std::min(4, popCount(center_pawns))) / 4.0f;

		return symmetric(pos, [&](Color c) {
			return 6.0f * stormAdvance(pos, c) * (0.5f + 0.5f * openness);
		});
	}

	//Idea: rooks on the 3rd/4th rank that can swing over to the enemy king's files
	float rookLifts(const EvalContext& ctx) {
		const Position& pos = ctx.pos;
		const AttackInfo& ai = attackInfo(pos);

		return symmetric(pos, [&](Color c) {
			const Bitboard enemy_king = pos.pieces[!c][KING];
			const Bitboard king_files = fileFill(enemy_king | east(enemy_king) | west(enemy_king));
			Bitboard rooks = pos.pieces[c][ROOK] & relative(c, rankBB(2) | rankBB(3));
			float score = 0.0f;

			while(rooks) {
				const Square r = popLsb(rooks);
				const Bitboard attacks = getRookAttacks(r, 0, pos.total_occupancy);
				if(!(((attacks & rankBB(rankOf(r))) | bb(r)) & king_files)) continue;
				score += 30.0f;
				if(fileOf(r) == 2 || fileOf(r) == 5) score += 10.0f;
				if(attacks & ai.kingZone[!c]) score += 15.0f;
			}
			return score;
		});
	}

	//Idea: f4 / h4 / h5 against a kingside king, halved if our king lives there too
	float fAndHPawnStorms(const EvalContext& ctx) {
		const Position& pos = ctx.pos;

		return symmetric(pos, [&](Color c) {
			if(fileOf(kingSquare(pos, !c)) < 5) return 0.0f;

			const Bitboard pawns = pos.pieces[c][PAWN];
			float score = 0.0f;
			if(pawns & relative(c, bb(F4))) score += 25.0f;
			if(pawns & relative(c, bb(H5))) score += 35.0f;
			else if(pawns & relative(c, bb(H4))) score += 25.0f;

			if(fileOf(kingSquare(pos, c)) >= 5) score *= 0.5f;
			return score;
		});
	}
}
