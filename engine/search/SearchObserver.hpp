#ifndef INCLUDED__CHESS_ENGINE__SEARCH_OBSERVER_HPP
#define INCLUDED__CHESS_ENGINE__SEARCH_OBSERVER_HPP

#include "DataTypes.hpp"
#include "EngineTypes.hpp"

struct SearchInfo;

class SearchObserver {
public:
	virtual ~SearchObserver() = default;

	//a move was just made, its subtree is about to be searched with child_info
	//(alpha / beta are from the view of the player to move AFTER the move)
	virtual void enterNode(Move move, const SearchInfo& child_info) = 0;

	//the subtree of the last entered move is done
	//not called for nodes a stop cut off (time up or setStopSearchFlag): their scores would be garbage,
	//so after a stop, enterNode calls stay open and the observer has to drop them itself
	virtual void leaveNode(EvalValue score) = 0;

	//open-ended searches (by time, depth ITERATIVE_DEEPENING) report every iteration of the iterative
	//deepening, each one a full new tree from the root; this comes right before each of them (depth 1, 2, ...)
	//fixed-depth searches only report their last iteration and never call this
	virtual void beginIteration(int depth) { (void)depth; }
};

#endif //!INCLUDED__CHESS_ENGINE__SEARCH_OBSERVER_HPP
