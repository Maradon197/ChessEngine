#ifndef INCLUDED__FLIGHT_SCHOOL__POSITIONS_HPP
#define INCLUDED__FLIGHT_SCHOOL__POSITIONS_HPP

#include <cstdint>
#include <string_view>
#include <vector>

//The positions Flight School flies through. Every FEN, perft count and expected move here was
//checked with python-chess, don't trust a new one before checking it somewhere else too

//a position for movegen / eval / search measurements
struct TestPosition {
	std::string_view name;
	std::string_view fen;
	std::string_view tests;	//what it is good for, shown in the report
	bool searchBenchmark;	//searched once by the search checks, up to the cap (keep these few, they are slow)
	std::vector<std::uint64_t> perft;	//known perft counts for depth 1, 2, ... (empty = none)
};

//a position with a right answer, for the tactics checks
struct TacticPosition {
	std::string_view name;
	std::string_view fen;
	std::string_view theme;
	std::vector<std::string_view> bestMoves;	//UCI, any of them counts as solved
	std::vector<std::string_view> avoidMoves;	//UCI, playing one of them is a failure even if bestMoves is empty
	int expectedDepth;	//the depth a working alpha-beta + quiescence should need, the report compares
	bool stretch;		//not expected to be solved yet, missing it is no failure
};

const std::vector<TestPosition>& getTestPositions();
const std::vector<TacticPosition>& getTacticPositions();

#endif
