#include "ComponentFunctions.hpp"

#include <array>

#include "DataTypes.hpp"
#include "Bitboard.hpp"
#include "AttackTables.hpp"
#include "AttackDetector.hpp"
#include "EngineTypes.hpp"
#include "ComponentHelpers.hpp"


namespace {
	//Calls f(attacker, victim, gain) for every enemy piece or pawn whose cheapest c officer attacking it
	//would win at least a pawn's worth: victim, minus the attacker if the victim is defended
	template <typename F>
	void forEachThreat(const Position& pos, Color c, F&& f) {
		Bitboard victims = pos.color_occupancy[!c] & ~pos.pieces[!c][KING];
		while (victims) {
			const Square victim = BB::popLSB(victims);
			const Bitboard attackers = attackersToSquare(victim, c, pos) & ch::officers(pos, c);
			if (!attackers) continue;

			int cheapest = KNIGHT;
			while (!(attackers & pos.pieces[c][cheapest])) ++cheapest;
			Bitboard attacker = attackers & pos.pieces[c][cheapest];

			int gain = ch::valueOf(ch::pieceTypeAt(pos, victim));
			if (isSquareAttacked(victim, !c, pos)) gain -= ch::valueOf(static_cast<PieceType>(cheapest));
			if (gain >= ch::valueOf(PAWN)) f(BB::popLSB(attacker), victim, gain);
		}
	}

	//enemy officers attacked by a c pawn
	Bitboard harassedByPawns(const Position& pos, Color c) {
		return ch::officers(pos, !c) & getAllPawnAttacks(c, pos.pieces[c][PAWN]);
	}

	//Calls f(from, to) for every direct check a c officer could give without simply being taken
	template <typename F>
	void forEachSafeCheck(const Position& pos, Color c, F&& f) {
		const Square king = ch::kingSquare(pos, !c);
		for (int type = KNIGHT; type <= QUEEN; ++type) {
			//squares from which this piece type would attack the king
			const Bitboard check_squares = getPieceAttacks(static_cast<PieceType>(type), c, king, pos.total_occupancy)
				& ~pos.color_occupancy[c];
			Bitboard pieces = pos.pieces[c][type];
			while (check_squares && pieces) {
				const Square from = BB::popLSB(pieces);
				Bitboard destinations = ch::attacksFrom(pos, c, from) & check_squares;
				while (destinations) {
					const Square to = BB::popLSB(destinations);
					const Bitboard defenders = attackersToSquare(to, !c, pos);
					const bool supported = attackersToSquare(to, c, pos) & ~BB::oneSquareBB(from);
					//the king alone can't take a supported piece
					if (!defenders || (defenders == pos.pieces[!c][KING] && supported)) f(from, to);
				}
			}
		}
	}
}

namespace components {
	//@return: sum of what officers win by taking (victim, minus cheapest attacker if defended), a full queen = 100, gains below a pawn are ignored
	float threatsMvvLvaScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			float score = 0.0f;
			forEachThreat(ctx.pos, c, [&](Square, Square, int gain) {
				score += 100.0f * gain / ch::valueOf(QUEEN);
			});
			return score;
		});
	}

	//@return: the threatened pieces and their cheapest attackers, moves: those captures (pseudo-legal)
	EvidenceBitboards threatsMvvLvaEvidence(const EvalContext& ctx) {
		EvidenceBitboards result = ch::evidence(ctx.pos, [&](Color c) {
			Bitboard result = 0;
			forEachThreat(ctx.pos, c, [&](Square attacker, Square victim, int) {
				result |= BB::oneSquareBB(attacker) | BB::oneSquareBB(victim);
			});
			return result;
		});
		ch::addMoves(result, ctx.pos, [&](Color c, Square from, Square to) {
			bool is_threat = false;
			forEachThreat(ctx.pos, c, [&](Square attacker, Square victim, int) {
				is_threat |= from == attacker && to == victim;
			});
			return is_threat;
		});
		return result;
	}

	//@return: threatened and undefended pawns, knights, bishops, rooks, queens, then defended rooks, queens attacked by something cheaper
	RawValues threatsMvvLvaRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			std::array<int, 7> counts{};
			forEachThreat(ctx.pos, c, [&](Square, Square victim, int gain) {
				const PieceType type = ch::pieceTypeAt(ctx.pos, victim);
				const bool defended = gain < ch::valueOf(type);	//defended knights and bishops are never worth it
				++counts[defended ? 5 + type - ROOK : type - PAWN];
			});
			return counts;
		});
	}

	//@return: +50 per enemy officer attacked by a pawn
	float pawnHarassmentScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return 50.0f * BB::popCount(harassedByPawns(ctx.pos, c));
		});
	}

	//@return: the harassed officers and the pawns attacking them, moves: those captures (pseudo-legal)
	EvidenceBitboards pawnHarassmentEvidence(const EvalContext& ctx) {
		EvidenceBitboards result = ch::evidence(ctx.pos, [&](Color c) {
			const Bitboard harassed = harassedByPawns(ctx.pos, c);
			return harassed | (getAllPawnAttacks(!c, harassed) & ctx.pos.pieces[c][PAWN]);
		});
		ch::addMoves(result, ctx.pos, [&](Color c, Square from, Square to) {
			return (ctx.pos.pieces[c][PAWN] & BB::oneSquareBB(from)) && (harassedByPawns(ctx.pos, c) & BB::oneSquareBB(to));
		});
		return result;
	}

	//@return: enemy knights, bishops, rooks, queens attacked by a pawn
	RawValues pawnHarassmentRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return ch::countOfficers(ctx.pos, !c, harassedByPawns(ctx.pos, c));
		});
	}

	//@return: +25 per direct check an officer could give without being taken for free
	float safeChecksScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			float score = 0.0f;
			forEachSafeCheck(ctx.pos, c, [&](Square, Square) { score += 25.0f; });
			return score;
		});
	}

	//@return: the officers that have a safe check and the squares they check from, moves: those checks (pseudo-legal)
	EvidenceBitboards safeChecksEvidence(const EvalContext& ctx) {
		EvidenceBitboards result = ch::evidence(ctx.pos, [&](Color c) {
			Bitboard result = 0;
			forEachSafeCheck(ctx.pos, c, [&](Square from, Square to) {
				result |= BB::oneSquareBB(from) | BB::oneSquareBB(to);
			});
			return result;
		});
		ch::addMoves(result, ctx.pos, [&](Color c, Square from, Square to) {
			bool is_check = false;
			forEachSafeCheck(ctx.pos, c, [&](Square check_from, Square check_to) {
				is_check |= from == check_from && to == check_to;
			});
			return is_check;
		});
		return result;
	}

	//@return: safe checks by knights, bishops, rooks, queens
	RawValues safeChecksRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			std::array<int, 4> counts{};
			forEachSafeCheck(ctx.pos, c, [&](Square from, Square) { ++counts[ch::pieceTypeAt(ctx.pos, from) - KNIGHT]; });
			return counts;
		});
	}
}
