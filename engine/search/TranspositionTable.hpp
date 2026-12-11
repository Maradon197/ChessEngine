#ifndef INCLUDED__CHESS_ENGINE__TRANSPOSITION_TABLE_HPP
#define INCLUDED__CHESS_ENGINE__TRANSPOSITION_TABLE_HPP

#include <cstdint>
#include <vector>

#include "DataTypes.hpp"
#include "EngineTypes.hpp"

enum class Bound : std::uint8_t { EXACT, LOWER, UPPER };

struct TTEntry {
	std::uint64_t hash_key = 0;
	Move best_move = 0;
	EvalValue score = 0.0f;
	int depth = -1;
	Bound bound = Bound::EXACT;
};

class TranspositionTable {
private:
	std::vector<TTEntry> entries;
	std::uint64_t index_mask = 0ULL;
public:
	explicit TranspositionTable(std::size_t size_mb = 16);
	void clear();

	const TTEntry* probe(std::uint64_t hash_key) const;
	void store(std::uint64_t hash_key, Move best_move, EvalValue score, int depth, Bound bound);
};

#endif //!INCLUDED__CHESS_ENGINE__TRANSPOSITION_TABLE_HPP
