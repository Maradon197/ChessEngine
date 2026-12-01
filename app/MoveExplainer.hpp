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
//	3. salience: the delta minus the median delta over all legal moves of the position, so principles that
//	   almost every move changes the same way (contest the center, ...) don't explain anything
//	4. normalized: divided by the principle's typical salience, measured once on Flight School's positions
//	5. the strongest positive saliences are the reasons, the most negative ones the objections
//Material won is reported on its own, it is not a principle.
//Everything of a position is computed once and kept until another position is asked about.
class MoveExplainer {
public:
	static constexpr std::size_t PRINCIPLE_COUNT = static_cast<std::size_t>(PrincipleId::COUNT);
	using Enabled = std::array<bool, PRINCIPLE_COUNT>;

	//move: a legal move of the board's position (a drawn arrow's from/to is enough, promotions become queens)
	MoveExplanation explain(const BoardState& board, Move move, const Enabled& enabled);

private:
	using Vector = std::array<float, PRINCIPLE_COUNT>;

	struct MoveDeltas {
		Move move = 0;
		Vector deltas{};
		int materialGain = 0;	//pawns, after the exchange
	};

	struct PositionAnalysis {
		Position position{};
		std::vector<MoveDeltas> moves;
		Vector median{};
	};

	static PositionAnalysis analyse(const BoardState& board, LegalMoveGenerator& generator);
	static const Vector& getScales();

	LegalMoveGenerator generator{};
	PositionAnalysis current;
	bool valid = false;
};

#endif
