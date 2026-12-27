#include "ComponentFunctions.hpp"

#include <array>

#include "DataTypes.hpp"
#include "Bitboard.hpp"
#include "AttackTables.hpp"
#include "AttackDetector.hpp"
#include "EngineTypes.hpp"
#include "ComponentHelpers.hpp"


namespace {
	//c's officers and king directly in front of an enemy passed pawn that no pawn kicks out within one move
	Bitboard blockaders(const Position& pos, Color c) {
		const Bitboard enemy_pawns = pos.pieces[!c][PAWN];
		const Bitboard pushed = BB::forward(!c, enemy_pawns) & ~pos.total_occupancy;
		const Bitboard kickable = getAllPawnAttacks(!c, enemy_pawns | pushed);
		const Bitboard stops = BB::forward(!c, ch::passedPawns(pos, !c));
		return (ch::officers(pos, c) | pos.pieces[c][KING]) & stops & ~kickable;
	}

	constexpr Bitboard A1_H8 = BB::oneSquareBB(ch::A1) | BB::getDiagonalMask(ch::A1);
	constexpr Bitboard H1_A8 = BB::oneSquareBB(ch::H1) | BB::getDiagonalMask(ch::H1);

	//c's bishops and queens on a long diagonal that see (or stand on) both center squares of it
	Bitboard longDiagonalPieces(const Position& pos, Color c) {
		Bitboard result = 0;
		for (const Bitboard diagonal : { A1_H8, H1_A8 }) {
			Bitboard pieces = (pos.pieces[c][BISHOP] | pos.pieces[c][QUEEN]) & diagonal;
			while (pieces) {
				const Square sq = BB::popLSB(pieces);
				const Bitboard seen = getBishopAttacks(sq, 0, pos.total_occupancy) | BB::oneSquareBB(sq);
				if (!(ch::CENTER & diagonal & ~seen)) BB::addSquare(result, sq);
			}
		}
		return result;
	}

	//Calls f(a, b) once for every two c pieces that see each other on a file (R, Q) or diagonal (B, Q)
	//if one of them reaches the 6th rank or further along that line
	template <typename F>
	void forEachBattery(const Position& pos, Color c, F&& f) {
		const Bitboard deep = ch::relative(c, BB::rankBB(5) | BB::rankBB(6) | BB::rankBB(7));
		const Bitboard file_pieces = pos.pieces[c][ROOK] | pos.pieces[c][QUEEN];
		const Bitboard diagonal_pieces = pos.pieces[c][BISHOP] | pos.pieces[c][QUEEN];

		Bitboard pieces = file_pieces | diagonal_pieces;
		while (pieces) {	//popped pieces are gone, so every pair comes up once
			const Square a = BB::popLSB(pieces);
			const Bitboard a_bb = BB::oneSquareBB(a);
			const Bitboard a_attacks = ch::attacksFrom(pos, c, a);

			Bitboard partners = 0;
			if (a_bb & file_pieces) partners |= a_attacks & BB::getFileMask(a) & file_pieces;
			if (a_bb & diagonal_pieces) partners |= a_attacks & BB::getDiagonalMask(a) & diagonal_pieces;
			partners &= pieces;
			while (partners) {
				const Square b = BB::popLSB(partners);
				const bool on_file = BB::getFileMask(a) & BB::oneSquareBB(b);
				const Bitboard line = on_file ? BB::getFileMask(a) & BB::getFileMask(b)
					: BB::getDiagonalMask(a) & BB::getDiagonalMask(b);
				if ((a_attacks | ch::attacksFrom(pos, c, b)) & line & deep) f(a, b);
			}
		}
	}
}

namespace components {
	//@return: +50 per piece or king directly in front of an enemy passed pawn that no pawn can kick out within one move
	float blockadeSquaresScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return 50.0f * BB::popCount(blockaders(ctx.pos, c));
		});
	}

	//@return: the blockading pieces and the passed pawns they stop
	EvidenceBitboards blockadeSquaresEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			const Bitboard pieces = blockaders(ctx.pos, c);
			return pieces | BB::forward(c, pieces);
		});
	}

	//@return: blockading knights, bishops, rooks, queens, kings
	RawValues blockadeSquaresRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			const Bitboard pieces = blockaders(ctx.pos, c);
			const auto officers = ch::countOfficers(ctx.pos, c, pieces);
			return std::array{ officers[0], officers[1], officers[2], officers[3], int(BB::popCount(pieces & ctx.pos.pieces[c][KING])) };
		});
	}

	//@return: +50 per enemy piece between a slider and a rook / queen / king worth more than both the slider and the piece
	float pinsScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			float score = 0.0f;
			ch::forEachLineThroughOnePiece(ctx.pos, c, [&](Square, Square blocker, Square target) {
				if (ch::isPin(ctx.pos, c, blocker, target)) score += 50.0f;
			});
			return score;
		});
	}

	//@return: the pinning sliders, the pinned pieces and the pieces behind them
	EvidenceBitboards pinsEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			Bitboard result = 0;
			ch::forEachLineThroughOnePiece(ctx.pos, c, [&](Square slider, Square blocker, Square target) {
				if (ch::isPin(ctx.pos, c, blocker, target))
					result |= BB::oneSquareBB(slider) | BB::oneSquareBB(blocker) | BB::oneSquareBB(target);
			});
			return result;
		});
	}

	//@return: pins to a rook, queen, king
	RawValues pinsRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			std::array<int, 3> counts{};
			ch::forEachLineThroughOnePiece(ctx.pos, c, [&](Square, Square blocker, Square target) {
				if (ch::isPin(ctx.pos, c, blocker, target)) ++counts[ch::pieceTypeAt(ctx.pos, target) - ROOK];
			});
			return counts;
		});
	}

	//@return: +50 per slider looking through one piece at a rook / queen / king worth more than itself, if it is not a pin
	float xRayAttacksScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			float score = 0.0f;
			ch::forEachLineThroughOnePiece(ctx.pos, c, [&](Square, Square blocker, Square target) {
				if (!ch::isPin(ctx.pos, c, blocker, target)) score += 50.0f;
			});
			return score;
		});
	}

	//@return: the x-raying sliders, the pieces in between (any color) and the pieces behind them
	EvidenceBitboards xRayAttacksEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			Bitboard result = 0;
			ch::forEachLineThroughOnePiece(ctx.pos, c, [&](Square slider, Square blocker, Square target) {
				if (!ch::isPin(ctx.pos, c, blocker, target))
					result |= BB::oneSquareBB(slider) | BB::oneSquareBB(blocker) | BB::oneSquareBB(target);
			});
			return result;
		});
	}

	//@return: x-rays through an own piece, through an enemy piece
	RawValues xRayAttacksRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			std::array<int, 2> counts{};
			ch::forEachLineThroughOnePiece(ctx.pos, c, [&](Square, Square blocker, Square target) {
				if (ch::isPin(ctx.pos, c, blocker, target)) return;
				++counts[(ctx.pos.color_occupancy[c] & BB::oneSquareBB(blocker)) ? 0 : 1];
			});
			return counts;
		});
	}

	//@return: +50 per bishop or queen on a1-h8 / h1-a8 that sees both center squares of that diagonal
	float longDiagonalsScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			return 50.0f * BB::popCount(longDiagonalPieces(ctx.pos, c));
		});
	}

	//@return: the bishops and queens controlling a long diagonal
	EvidenceBitboards longDiagonalsEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			return longDiagonalPieces(ctx.pos, c);
		});
	}

	//@return: bishops, queens controlling a long diagonal
	RawValues longDiagonalsRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			const Bitboard pieces = longDiagonalPieces(ctx.pos, c);
			return std::array{ int(BB::popCount(pieces & ctx.pos.pieces[c][BISHOP])), int(BB::popCount(pieces & ctx.pos.pieces[c][QUEEN])) };
		});
	}

	//@return: +50 per pair of sliders seeing each other on a file or diagonal, if the line reaches the 6th rank or further
	float batteriesScore(const EvalContext& ctx) {
		return ch::symmetric(ctx.pos, [&](Color c) {
			float score = 0.0f;
			forEachBattery(ctx.pos, c, [&](Square, Square) { score += 50.0f; });
			return score;
		});
	}

	//@return: the pieces forming batteries
	EvidenceBitboards batteriesEvidence(const EvalContext& ctx) {
		return ch::evidence(ctx.pos, [&](Color c) {
			Bitboard result = 0;
			forEachBattery(ctx.pos, c, [&](Square a, Square b) {
				result |= BB::oneSquareBB(a) | BB::oneSquareBB(b);
			});
			return result;
		});
	}

	//@return: batteries on files, on diagonals
	RawValues batteriesRaw(const EvalContext& ctx) {
		return ch::rawValues(ctx.pos, [&](Color c) {
			std::array<int, 2> counts{};
			forEachBattery(ctx.pos, c, [&](Square a, Square b) { ++counts[BB::getFile(a) == BB::getFile(b) ? 0 : 1]; });
			return counts;
		});
	}
}
