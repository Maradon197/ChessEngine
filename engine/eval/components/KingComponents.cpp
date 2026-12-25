#include "ComponentFunctions.hpp"

#include <algorithm>
#include <array>

#include "DataTypes.hpp"
#include "Bitboard.hpp"
#include "AttackTables.hpp"
#include "AttackDetector.hpp"
#include "EngineTypes.hpp"
#include "ComponentHelpers.hpp"


namespace {
	//c's officers that attack at least one square next to the enemy king
	Bitboard harassers(const Position& pos, Color c) {
		const Bitboard ring = ch::kingRing(pos, !c);
		Bitboard result = 0;
		Bitboard pieces = ch::officers(pos, c);
		while (pieces) {
			const Square sq = BB::popLSB(pieces);
			if (ch::attacksFrom(pos, c, sq) & ring) BB::addSquare(result, sq);
		}
		return result;
	}

	//squares next to the enemy king that at least minAttackers of c's pieces and pawns (no king) attack
	Bitboard attackedRing(const Position& pos, Color c, int minAttackers) {
		Bitboard result = 0;
		Bitboard ring = ch::kingRing(pos, !c);
		while (ring) {
			const Square sq = BB::popLSB(ring);
			if (BB::popCount(attackersToSquare(sq, c, pos) & ~pos.pieces[c][KING]) >= minAttackers) BB::addSquare(result, sq);
		}
		return result;
	}

	//all of c's pieces and pawns (no king) that attack one of the given squares
	Bitboard attackersToAny(const Position& pos, Color c, Bitboard squares) {
		Bitboard result = 0;
		while (squares) result |= attackersToSquare(BB::popLSB(squares), c, pos);
		return result & ~pos.pieces[c][KING];
	}

	//squares next to c's king that are attacked, but also covered by a piece or pawn of c
	Bitboard defendedRing(const Position& pos, Color c) {
		Bitboard result = 0;
		Bitboard attacked = attackedRing(pos, !c, 1);
		while (attacked) {
			const Square sq = BB::popLSB(attacked);
			if (attackersToSquare(sq, c, pos) & ~pos.pieces[c][KING]) BB::addSquare(result, sq);
		}
		return result;
	}

	//c's officers that are at most 4 king moves away from the enemy king
	Bitboard closeAttackers(const Position& pos, Color c) {
		Bitboard result = 0;
		Bitboard pieces = ch::officers(pos, c);
		while (pieces) {
			const Square sq = BB::popLSB(pieces);
			if (BB::getDistance(sq, ch::kingSquare(pos, !c)) <= 4) BB::addSquare(result, sq);
		}
		return result;
	}

	//c's pawns that crossed onto the 4th rank or further on the files of an enemy king that left the center
	Bitboard stormPawns(const Position& pos, Color c) {
		const bool king_in_center = pos.pieces[!c][KING] & (BB::fileBB(3) | BB::fileBB(4));
		if (king_in_center) return 0;
		const Bitboard advanced = ~ch::relative(c, BB::rankBB(0) | BB::rankBB(1) | BB::rankBB(2));
		return pos.pieces[c][PAWN] & ch::kingFiles(pos, !c) & advanced;
	}

	//own pawns 1 (directly) or 2 ranks in front of the king, on his and the neighbour files
	Bitboard shieldPawns(const Position& pos, Color c, bool directly) {
		const Bitboard king = pos.pieces[c][KING];
		Bitboard front = BB::forward(c, king | BB::sideways(king));
		if (!directly) front = BB::forward(c, front);
		return pos.pieces[c][PAWN] & front;
	}

	//files at c's king without c pawns, enemyPawns: with (semi-open) or without (open) enemy pawns on them
	Bitboard weakKingFiles(const Position& pos, Color c, bool enemyPawns) {
		const Bitboard own_pawn_files = BB::fileFill(pos.pieces[c][PAWN]);
		const Bitboard enemy_pawn_files = BB::fileFill(pos.pieces[!c][PAWN]);
		return ch::kingFiles(pos, c) & ~own_pawn_files & (enemyPawns ? enemy_pawn_files : ~enemy_pawn_files);
	}

	//empty, unattacked squares in front of a king on his back rank while the enemy has rooks or queens
	Bitboard luft(const Position& pos, Color c) {
		const Bitboard king = pos.pieces[c][KING];
		if (!(king & ch::relative(c, BB::rankBB(0)))) return 0;
		if (!(pos.pieces[!c][ROOK] | pos.pieces[!c][QUEEN])) return 0;

		Bitboard result = 0;
		Bitboard candidates = BB::forward(c, king | BB::sideways(king)) & ~pos.total_occupancy;
		while (candidates) {
			const Square sq = BB::popLSB(candidates);
			if (!isSquareAttacked(sq, !c, pos)) BB::addSquare(result, sq);
		}
		return result;
	}

	bool hasCastlingRight(const Position& pos, Color c, CastlingInfo wing) {
		return pos.castling_rights & wing & (c == WHITE ? REVOKE_BLACK_CASTLES : REVOKE_WHITE_CASTLES);
	}

	Square castlingRook(Color c, CastlingInfo wing) {
		if (wing == SHORT_CASTLE) return c == WHITE ? WHITE_RIGHT_ROOK_HOME_SQUARE : BLACK_RIGHT_ROOK_HOME_SQUARE;
		return c == WHITE ? WHITE_LEFT_ROOK_HOME_SQUARE : BLACK_LEFT_ROOK_HOME_SQUARE;
	}

	//right is there, nothing in between and the king doesn't start, pass or land in check
	bool canCastleNow(const Position& pos, Color c, CastlingInfo wing) {
		const Square king = ch::kingSquare(pos, c);
		if (!hasCastlingRight(pos, c, wing)) return false;
		if (getSquaresBetween(king, castlingRook(c, wing)) & pos.total_occupancy) return false;
		const int step = wing == SHORT_CASTLE ? 1 : -1;
		return !isSquareAttacked(king, !c, pos)
			&& !isSquareAttacked(static_cast<Square>(king + step), !c, pos)
			&& !isSquareAttacked(static_cast<Square>(king + 2 * step), !c, pos);
	}

	//pawns of both colors within 3 king moves of c's king
	Bitboard pawnsNearKing(const Position& pos, Color c) {
		Bitboard result = 0;
		Bitboard pawns = pos.pieces[WHITE][PAWN] | pos.pieces[BLACK][PAWN];
		while (pawns) {
			const Square sq = BB::popLSB(pawns);
			if (BB::getDistance(sq, ch::kingSquare(pos, c)) <= 3) BB::addSquare(result, sq);
		}
		return result;
	}

	//if c's king stands on one of them, this passed pawn promotes by force in a pure pawn ending
	Bitboard keySquares(Color c, Square pawn) {
		const Bitboard bb = BB::oneSquareBB(pawn);
		const Bitboard last_ranks = ch::relative(c, BB::rankBB(6) | BB::rankBB(7));
		if (bb & (BB::fileBB(0) | BB::fileBB(7)))	//rook pawn: b7 + b8 / g7 + g8
			return BB::fileFill(BB::sideways(bb)) & last_ranks;

		const Bitboard one_ahead = BB::forward(c, bb);
		const Bitboard two_ahead = BB::forward(c, one_ahead);
		Bitboard result = two_ahead | BB::sideways(two_ahead);
		if (ch::relRank(c, pawn) >= 4) result |= one_ahead | BB::sideways(one_ahead);
		return result;
	}

	//c's passed pawns that have c's king on one of their key squares
	Bitboard pawnsWithKeySquareTaken(const Position& pos, Color c) {
		Bitboard result = 0;
		Bitboard passed = ch::passedPawns(pos, c);
		while (passed) {
			const Square pawn = BB::popLSB(passed);
			if (keySquares(c, pawn) & pos.pieces[c][KING]) BB::addSquare(result, pawn);
		}
		return result;
	}

	//0 on the d/e-file or 4th/5th rank, 3 on the edge
	int centerFileDistance(Square sq) { return BB::getFile(sq) < 4 ? 3 - BB::getFile(sq) : BB::getFile(sq) - 4; }
	int centerRankDistance(Square sq) { return BB::getRank(sq) < 4 ? 3 - BB::getRank(sq) : BB::getRank(sq) - 4; }

	//0 on the center squares, 6 in the corners
	int centerDistance(Square sq) { return centerFileDistance(sq) + centerRankDistance(sq); }

	//of these complete files: the king's own file, his neighbour files
	std::array<int, 2> countKingFiles(const Position& pos, Color c, Bitboard files) {
		const Bitboard king_file = BB::fileFill(pos.pieces[c][KING]);
		return { BB::popCount(files & king_file & BB::rankBB(0)), BB::popCount(files & ~king_file & BB::rankBB(0)) };
	}
}

namespace components {
	//King safety
	//@return: +25 per officer (N, B, R, Q) attacking a square next to the enemy king
	float kingHarassersScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return 25.0f * BB::popCount(harassers(ctx.pos, c));
		});
	}

	//@return: the officers that attack a square next to the enemy king
	EvidenceBitboards kingHarassersEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return harassers(ctx.pos, c);
		});
	}

	//@return: harassing knights, bishops, rooks, queens
	RawValues kingHarassersRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return ch::countOfficers(ctx.pos, c, harassers(ctx.pos, c));
		});
	}

	//@return: how close the king is to the center (corner 0, center 100), more central = higher
	float kingCentralityScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return (6 - centerDistance(ch::kingSquare(ctx.pos, c))) / 6.0f * 100.0f;
		});
	}

	//@return: the kings that are not in a corner
	EvidenceBitboards kingCentralityEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return centerDistance(ch::kingSquare(ctx.pos, c)) < 6 ? ctx.pos.pieces[c][KING] : Bitboard{ 0 };
		});
	}

	//@return: files to the center (0-3), ranks to the center (0-3)
	RawValues kingCentralityRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			const Square king = ch::kingSquare(ctx.pos, c);
			return std::array{ centerFileDistance(king), centerRankDistance(king) };
		});
	}

	//@return: +33 per own pawn directly in front of the king (3 files), +16 if it is one rank further
	float pawnsInFrontOfKingScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return 33.0f * BB::popCount(shieldPawns(ctx.pos, c, true))
				+ 16.0f * BB::popCount(shieldPawns(ctx.pos, c, false));
		});
	}

	//@return: the pawns 1 or 2 ranks in front of their king
	EvidenceBitboards pawnsInFrontOfKingEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return shieldPawns(ctx.pos, c, true) | shieldPawns(ctx.pos, c, false);
		});
	}

	//@return: own pawns 1 rank, 2 ranks in front of the king
	RawValues pawnsInFrontOfKingRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(BB::popCount(shieldPawns(ctx.pos, c, true))), int(BB::popCount(shieldPawns(ctx.pos, c, false))) };
		});
	}

	//@return: -33 per file without any pawns at the own king (3 files)
	float openFilesAtKingScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return -33.0f * BB::popCount(weakKingFiles(ctx.pos, c, false) & BB::rankBB(0));
		});
	}

	//@return: the complete open files at each king, including whatever stands on them
	EvidenceBitboards openFilesAtKingEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return weakKingFiles(ctx.pos, c, false);
		});
	}

	//@return: king's file is open (0/1), open neighbour files
	RawValues openFilesAtKingRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return countKingFiles(ctx.pos, c, weakKingFiles(ctx.pos, c, false));
		});
	}

	//@return: -33 per file at the own king (3 files) with only enemy pawns on it
	float semiOpenFilesAtKingScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return -33.0f * BB::popCount(weakKingFiles(ctx.pos, c, true) & BB::rankBB(0));
		});
	}

	//@return: the complete semi-open files at each king, including whatever stands on them
	EvidenceBitboards semiOpenFilesAtKingEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return weakKingFiles(ctx.pos, c, true);
		});
	}

	//@return: king's file is semi-open (0/1), semi-open neighbour files
	RawValues semiOpenFilesAtKingRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return countKingFiles(ctx.pos, c, weakKingFiles(ctx.pos, c, true));
		});
	}

	//@return: +50 per safe empty square in front of a king on his back rank (max. 100), 0 if the enemy has no rooks or queens
	float kingLuftScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return std::min(100.0f, 50.0f * BB::popCount(luft(ctx.pos, c)));
		});
	}

	//@return: the back rank kings with luft and their escape squares
	EvidenceBitboards kingLuftEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			const Bitboard escapes = luft(ctx.pos, c);
			return escapes ? escapes | ctx.pos.pieces[c][KING] : Bitboard{ 0 };
		});
	}

	//@return: safe empty squares in front of a back rank king
	RawValues kingLuftRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(BB::popCount(luft(ctx.pos, c))) };
		});
	}

	//@return: per wing: +50 if castling is possible right now, +25 if only the right is left
	float kingCanCastleScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			float score = 0.0f;
			for (const CastlingInfo wing : { SHORT_CASTLE, LONG_CASTLE }) {
				if (canCastleNow(ctx.pos, c, wing)) score += 50.0f;
				else if (hasCastlingRight(ctx.pos, c, wing)) score += 25.0f;
			}
			return score;
		});
	}

	//@return: the king and every rook he still has castling rights with, moves: the castling moves possible right now
	EvidenceBitboards kingCanCastleEvidence(const EvalContext& ctx) {
		EvidenceBitboards result = ch::evidence(ctx.pos, [&](Color c) {
			Bitboard result = 0;
			for (const CastlingInfo wing : { SHORT_CASTLE, LONG_CASTLE })
				if (hasCastlingRight(ctx.pos, c, wing))
					result |= ctx.pos.pieces[c][KING] | BB::oneSquareBB(castlingRook(c, wing));
			return result;
		});
		ch::addMoves(result, ctx.pos, [&](Color c, Square from, Square to) {
			if (from != ch::kingSquare(ctx.pos, c)) return false;
			return (to == from + 2 && canCastleNow(ctx.pos, c, SHORT_CASTLE))
				|| (to == from - 2 && canCastleNow(ctx.pos, c, LONG_CASTLE));
		});
		return result;
	}

	//@return: short right, long right, short possible now, long possible now (0/1 each)
	RawValues kingCanCastleRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{
				int(hasCastlingRight(ctx.pos, c, SHORT_CASTLE)), int(hasCastlingRight(ctx.pos, c, LONG_CASTLE)),
				int(canCastleNow(ctx.pos, c, SHORT_CASTLE)), int(canCastleNow(ctx.pos, c, LONG_CASTLE)) };
		});
	}

	//Attack pressure
	//@return: share of the squares next to the enemy king that are attacked (all = 100)
	float kingAttackersScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return 100.0f * BB::popCount(attackedRing(ctx.pos, c, 1)) / BB::popCount(ch::kingRing(ctx.pos, !c));
		});
	}

	//@return: the attacked squares next to the kings and the pieces and pawns attacking them
	EvidenceBitboards kingAttackersEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			const Bitboard squares = attackedRing(ctx.pos, c, 1);
			return squares | attackersToAny(ctx.pos, c, squares);
		});
	}

	//@return: attacked squares next to the enemy king, all squares next to him
	RawValues kingAttackersRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(BB::popCount(attackedRing(ctx.pos, c, 1))), int(BB::popCount(ch::kingRing(ctx.pos, !c))) };
		});
	}

	//@return: share of the squares next to the own king that are attacked but also covered by something other than the king (all = 100)
	float kingDefendersScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return 100.0f * BB::popCount(defendedRing(ctx.pos, c)) / BB::popCount(ch::kingRing(ctx.pos, c));
		});
	}

	//@return: the attacked but covered squares next to the kings and the pieces and pawns covering them
	EvidenceBitboards kingDefendersEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			const Bitboard squares = defendedRing(ctx.pos, c);
			return squares | attackersToAny(ctx.pos, c, squares);
		});
	}

	//@return: attacked but covered squares next to the own king
	RawValues kingDefendersRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(BB::popCount(defendedRing(ctx.pos, c))) };
		});
	}

	//@return: per officer near the enemy king: 40 / 30 / 20 / 10 at a distance of 1 / 2 / 3 / 4 king moves
	float attackerDistanceScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			float score = 0.0f;
			Bitboard pieces = closeAttackers(ctx.pos, c);
			while (pieces) score += 10.0f * (5 - BB::getDistance(BB::popLSB(pieces), ch::kingSquare(ctx.pos, !c)));
			return score;
		});
	}

	//@return: the officers at most 4 king moves away from the enemy king
	EvidenceBitboards attackerDistanceEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return closeAttackers(ctx.pos, c);
		});
	}

	//@return: officers at a distance of 1, 2, 3, 4 king moves from the enemy king
	RawValues attackerDistanceRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			std::array<int, 4> counts{};
			Bitboard pieces = closeAttackers(ctx.pos, c);
			while (pieces) ++counts[BB::getDistance(BB::popLSB(pieces), ch::kingSquare(ctx.pos, !c)) - 1];
			return counts;
		});
	}

	//@return: +25 per square next to the enemy king that is attacked at least twice
	float attackerCoordinationScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return 25.0f * BB::popCount(attackedRing(ctx.pos, c, 2));
		});
	}

	//@return: the squares next to the kings attacked at least twice and the pieces and pawns attacking them
	EvidenceBitboards attackerCoordinationEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			const Bitboard squares = attackedRing(ctx.pos, c, 2);
			return squares | attackersToAny(ctx.pos, c, squares);
		});
	}

	//@return: squares next to the enemy king attacked exactly twice, three times or more
	RawValues attackerCoordinationRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			const int three_or_more = BB::popCount(attackedRing(ctx.pos, c, 3));
			return std::array{ BB::popCount(attackedRing(ctx.pos, c, 2)) - three_or_more, three_or_more };
		});
	}

	//@return: +15 / 30 / 45 / 60 per pawn on the 4th / 5th / 6th / 7th rank on the files of an enemy king off the d/e-file
	float pawnStormStrengthScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			float score = 0.0f;
			Bitboard pawns = stormPawns(ctx.pos, c);
			while (pawns) score += 15.0f * (ch::relRank(c, BB::popLSB(pawns)) - 2);
			return score;
		});
	}

	//@return: the pawns storming the enemy king
	EvidenceBitboards pawnStormStrengthEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return stormPawns(ctx.pos, c);
		});
	}

	//@return: storming pawns on the 4th, 5th, 6th, 7th rank
	RawValues pawnStormStrengthRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			std::array<int, 4> counts{};
			Bitboard pawns = stormPawns(ctx.pos, c);
			while (pawns) ++counts[ch::relRank(c, BB::popLSB(pawns)) - 3];
			return counts;
		});
	}

	//King as a piece
	//@return: +30 / 20 / 10 per pawn of any color at a distance of 1 / 2 / 3 king moves from the own king
	float kingPawnProximityScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			float score = 0.0f;
			Bitboard pawns = pawnsNearKing(ctx.pos, c);
			while (pawns) score += 10.0f * (4 - BB::getDistance(BB::popLSB(pawns), ch::kingSquare(ctx.pos, c)));
			return score;
		});
	}

	//@return: the pawns at most 3 king moves away from a king and that king
	EvidenceBitboards kingPawnProximityEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			const Bitboard pawns = pawnsNearKing(ctx.pos, c);
			return pawns ? pawns | ctx.pos.pieces[c][KING] : Bitboard{ 0 };
		});
	}

	//@return: own pawns at a distance of 1, 2, 3 from the king, then enemy pawns at 1, 2, 3
	RawValues kingPawnProximityRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			std::array<int, 6> counts{};
			Bitboard pawns = pawnsNearKing(ctx.pos, c);
			while (pawns) {
				const Square sq = BB::popLSB(pawns);
				const bool is_own = ctx.pos.pieces[c][PAWN] & BB::oneSquareBB(sq);
				++counts[(is_own ? 0 : 3) + BB::getDistance(sq, ch::kingSquare(ctx.pos, c)) - 1];
			}
			return counts;
		});
	}

	//@return: +100 if the king stands on a key square of an own passed pawn
	float kingKeySquaresOccupancyScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return pawnsWithKeySquareTaken(ctx.pos, c) ? 100.0f : 0.0f;
		});
	}

	//@return: the king on a key square and the passed pawns it belongs to
	EvidenceBitboards kingKeySquaresOccupancyEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			const Bitboard pawns = pawnsWithKeySquareTaken(ctx.pos, c);
			return pawns ? pawns | ctx.pos.pieces[c][KING] : Bitboard{ 0 };
		});
	}

	//@return: own passed pawns whose key squares the king stands on
	RawValues kingKeySquaresOccupancyRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			return std::array{ int(BB::popCount(pawnsWithKeySquareTaken(ctx.pos, c))) };
		});
	}
}
