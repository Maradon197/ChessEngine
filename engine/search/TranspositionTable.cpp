#include "TranspositionTable.hpp"

#include <algorithm>


TranspositionTable::TranspositionTable(std::size_t size_mb) {
	std::size_t count = 1;
	while (count * 2 * sizeof(TTEntry)
		<= size_mb * 1048576) {
		count *= 2;
	}
	entries.resize(count);		//potentially make this compile- time known explicitly?
	index_mask = count - 1;
}

void TranspositionTable::clear() {
	std::fill(entries.begin(), entries.end(), TTEntry{});
}

const TTEntry* TranspositionTable::probe(std::uint64_t key) const {
	const TTEntry& entry = entries[key & index_mask];
	return (entry.depth >= 0 && entry.hash_key == key) ? &entry : nullptr;
}

void TranspositionTable::store(std::uint64_t hash_key, Move best_move, EvalValue score, int depth, Bound bound) {
	entries[hash_key & index_mask] = { hash_key, best_move, score, depth, bound };
}
