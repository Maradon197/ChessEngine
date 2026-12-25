#include "ComponentFunctions.hpp"

#include <array>

#include "DataTypes.hpp"
#include "Bitboard.hpp"
#include "AttackTables.hpp"
#include "AttackDetector.hpp"
#include "EngineTypes.hpp"
#include "ComponentHelpers.hpp"


namespace components {
	//@return: +50 per knight on an outpost square (see outpostSquares)
	float knightsOnOutpostsScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return 50.0f * BB::popCount(ctx.pos.pieces[c][KNIGHT] & ch::outpostSquares(ctx.pos, c));
		});
	}

	//@return: the knights on outpost squares
	EvidenceBitboards knightsOnOutpostsEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return ctx.pos.pieces[c][KNIGHT] & ch::outpostSquares(ctx.pos, c);
		});
	}

	//@return: knights on outposts
	RawValues knightsOnOutpostsRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(BB::popCount(ctx.pos.pieces[c][KNIGHT] & ch::outpostSquares(ctx.pos, c))) };
		});
	}

	//@return: per knight: 12.5 * (safe squares - 4), safe = no own piece on it and not attacked by an enemy pawn
	float knightMobilityScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			float score = 0.0f;
			Bitboard pieces = ctx.pos.pieces[c][KNIGHT];
			while (pieces) score += 12.5f * (BB::popCount(ch::mobilitySquares(ctx.pos, c, BB::popLSB(pieces))) - 4);
			return score;
		});
	}

	//@return: the knights and every safe square they can go to
	EvidenceBitboards knightMobilityEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return ch::withMobility(ctx.pos, c, ctx.pos.pieces[c][KNIGHT]);
		});
	}

	//@return: knights, their safe squares together, safe squares of the least mobile one
	RawValues knightMobilityRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return ch::countMobility(ctx.pos, c, ctx.pos.pieces[c][KNIGHT]);
		});
	}
}
