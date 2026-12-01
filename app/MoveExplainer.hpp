#ifndef MOVEEXPLAINER_HPP
#define MOVEEXPLAINER_HPP

#include <array>
#include <cstddef>
#include <vector>

#include "DataTypes.hpp"
#include "BoardState.hpp"
#include "EngineTypes.hpp"
#include "GuiTypes.hpp"
#include "LegalMoveGenerator.hpp"

//Tells which principles speak for or against a move, only from the principle vector (nothing is searched):
//	1. delta: the vector after the move minus the one before, both from the mover's view
//	2. settled: "after" is measured once the exchange on the destination square is over
//	3. salience: the delta minus the (trimmed) mean delta over all legal moves of the position, so principles that
//	   almost every move changes the same way (contest the center, ...) don't explain anything, while a move that
//	   avoids what many other moves would cost still counts for it
//	4. normalized: divided by the principle's typical salience, measured once on Flight School's positions
//	5. the strongest positive saliences are the reasons, the most negative ones the objections
//Material won is reported on its own, it is not a principle.
//Everything of a position is computed once and kept until another position is asked about.
//
//illustrate() shows what one principle is about on the board, without knowing anything about the principle:
//	squares		the pieces the principle's value depends on (taking the piece off changes it), before or after the
//				move, whichever changed more: what the move built up, or what it gave away
//	arrow		for a reason the move itself, for an objection the legal move this principle likes most
//	ghosts		if the principle only applies after the exchange that follows the move: the pieces as they stand then,
//				faint where they will be, faded where they are now (and the squares are measured in that position)
class MoveExplainer {
public:
	static constexpr std::size_t PRINCIPLE_COUNT = static_cast<std::size_t>(PrincipleId::COUNT);
	using Enabled = std::array<bool, PRINCIPLE_COUNT>;

	//move: a legal move of the board's position (a drawn arrow's from/to is enough, promotions become queens)
	MoveExplanation explain(const BoardState& board, Move move, const Enabled& enabled);

	struct Illustration {
		std::vector<Square> squares;
		std::vector<Move> arrows;
		std::vector<GhostPiece> ghosts;	//pieces that will stand there once the exchange is over
		std::vector<Square> faded;	//pieces that won't
	};
	Illustration illustrate(const BoardState& board, Move move, PrincipleId principle, bool objection);

private:
	using Vector = std::array<float, PRINCIPLE_COUNT>;

	struct MoveDeltas {
		Move move = 0;
		Vector deltas{};
		int materialGain = 0;	//pawns, after the exchange
	};

	struct PositionAnalysis {
		Position position{};
		Vector before{};	//the principle vector of the position itself
		std::vector<MoveDeltas> moves;
		Vector baseline{};	//what a typical legal move does to each principle
	};

	static PositionAnalysis analyse(const BoardState& board, LegalMoveGenerator& generator);
	void prepare(const BoardState& board);
	const MoveDeltas* findMove(Move move) const;
	//the move, then the exchange on its destination square: the positions after each of these half-moves
	std::vector<Position> playOut(const BoardState& board, Move move);
	//half-moves after the move until the principle's change is (mostly) there, 0: the move itself does it
	int findDelay(std::size_t principle, const MoveDeltas& move, const std::vector<Position>& line) const;
	static const Vector& getScales();

	LegalMoveGenerator generator{};
	PositionAnalysis current;
	bool valid = false;
};

#endif
