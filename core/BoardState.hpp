#ifndef BOARDSTATE
#define BOARDSTATE

#include <vector>

#include "DataTypes.hpp"
#include "Zobrist.hpp"

class BoardState {
private:
	Position position{};
	std::vector<Position> undoable_history{};

	void updateOccupanciesToMatchPieceBB();
public:
	void setStartingPosition();
	void setPosition(const Position& new_position) { 
		position = new_position; 
		position.hash_key = Zobrist::computeKeyFromScratch(position);
		undoable_history.clear(); 
	}

	bool makeMove(Move m);
	int unmakeMove();

	const Position& getPosition() const;

	GameStatus getGameStatus(const MoveList& legalMoves) const;
	GameStatus getDrawStatus() const;
};
#endif
