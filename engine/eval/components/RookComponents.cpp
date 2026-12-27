#include "ComponentFunctions.hpp"

#include <array>

#include "DataTypes.hpp"
#include "Bitboard.hpp"
#include "AttackTables.hpp"
#include "AttackDetector.hpp"
#include "EngineTypes.hpp"
#include "ComponentHelpers.hpp"


namespace {
	//rooks that see another own rook on the same rank
	Bitboard connectedRooks(const Position& pos, Color c) {
		Bitboard result = 0;
		Bitboard rooks = pos.pieces[c][ROOK];
		while (rooks) {
			const Square sq = BB::popLSB(rooks);
			if (getRookAttacks(sq, 0, pos.total_occupancy) & BB::getRankMask(sq) & pos.pieces[c][ROOK]) BB::addSquare(result, sq);
		}
		return result;
	}

	//c's rooks on files without c pawns, enemyPawns: with (semi-open) or without (open) enemy pawns
	Bitboard rooksOnFreeFiles(const Position& pos, Color c, bool enemyPawns) {
		const Bitboard enemy_pawn_files = BB::fileFill(pos.pieces[!c][PAWN]);
		return pos.pieces[c][ROOK] & ~BB::fileFill(pos.pieces[c][PAWN]) & (enemyPawns ? enemy_pawn_files : ~enemy_pawn_files);
	}

	//only counts if there is something to do on the 7th: pawns to eat or a king to cut off on the 8th
	Bitboard rooksOnSeventh(const Position& pos, Color c) {
		const Bitboard seventh = ch::relative(c, BB::rankBB(6));
		const Bitboard eighth = ch::relative(c, BB::rankBB(7));
		const bool has_targets = (pos.pieces[!c][PAWN] & seventh) || (pos.pieces[!c][KING] & eighth);
		return has_targets ? pos.pieces[c][ROOK] & seventh : Bitboard{ 0 };
	}

	Bitboard liftedRooks(const Position& pos, Color c) {
		return pos.pieces[c][ROOK] & ch::relative(c, BB::rankBB(2));
	}
}

namespace components {
	//@return: +100 if two rooks see each other on the same rank (same file: see batteries)
	float connectedRooksScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return connectedRooks(ctx.pos, c) ? 100.0f : 0.0f;
		});
	}

	//@return: the connected rooks
	EvidenceBitboards connectedRooksEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return connectedRooks(ctx.pos, c);
		});
	}

	//@return: rooks connected on a rank (0/1)
	RawValues connectedRooksRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(connectedRooks(ctx.pos, c) != 0) };
		});
	}

	//@return: +50 per rook on a file without any pawns
	float rookOnOpenFileScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return 50.0f * BB::popCount(rooksOnFreeFiles(ctx.pos, c, false));
		});
	}

	//@return: the rooks on open files
	EvidenceBitboards rookOnOpenFileEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return rooksOnFreeFiles(ctx.pos, c, false);
		});
	}

	//@return: rooks on open files
	RawValues rookOnOpenFileRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(BB::popCount(rooksOnFreeFiles(ctx.pos, c, false))) };
		});
	}

	//@return: +50 per rook on a file with only enemy pawns
	float rookOnSemiOpenFileScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return 50.0f * BB::popCount(rooksOnFreeFiles(ctx.pos, c, true));
		});
	}

	//@return: the rooks on semi-open files
	EvidenceBitboards rookOnSemiOpenFileEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return rooksOnFreeFiles(ctx.pos, c, true);
		});
	}

	//@return: rooks on semi-open files
	RawValues rookOnSemiOpenFileRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(BB::popCount(rooksOnFreeFiles(ctx.pos, c, true))) };
		});
	}

	//@return: +50 per rook on the 7th rank if there are enemy pawns on it or the enemy king is on the 8th
	float rookOnSeventhScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return 50.0f * BB::popCount(rooksOnSeventh(ctx.pos, c));
		});
	}

	//@return: the rooks on the 7th rank that have something to do there
	EvidenceBitboards rookOnSeventhEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return rooksOnSeventh(ctx.pos, c);
		});
	}

	//@return: rooks with a job on the 7th rank
	RawValues rookOnSeventhRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(BB::popCount(rooksOnSeventh(ctx.pos, c))) };
		});
	}

	//@return: +50 per rook on its 3rd rank
	float liftedRookScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return 50.0f * BB::popCount(liftedRooks(ctx.pos, c));
		});
	}

	//@return: the lifted rooks
	EvidenceBitboards liftedRookEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return liftedRooks(ctx.pos, c);
		});
	}

	//@return: rooks on their 3rd rank
	RawValues liftedRookRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(BB::popCount(liftedRooks(ctx.pos, c))) };
		});
	}

	//@return: per rook: 7 * (safe squares - 7), safe = no own piece on it and not attacked by an enemy pawn
	float rookMobilityScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			float score = 0.0f;
			Bitboard pieces = ctx.pos.pieces[c][ROOK];
			while (pieces) score += 7.0f * (BB::popCount(ch::mobilitySquares(ctx.pos, c, BB::popLSB(pieces))) - 7);
			return score;
		});
	}

	//@return: the rooks and every safe square they can go to
	EvidenceBitboards rookMobilityEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return ch::withMobility(ctx.pos, c, ctx.pos.pieces[c][ROOK]);
		});
	}

	//@return: rooks, their safe squares together, safe squares of the least mobile one
	RawValues rookMobilityRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return ch::countMobility(ctx.pos, c, ctx.pos.pieces[c][ROOK]);
		});
	}
}
