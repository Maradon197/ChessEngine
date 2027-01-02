#include "Searcher.hpp"
#include "SearchObserver.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>

#include "DataTypes.hpp"
#include "EngineTypes.hpp"

#include "BoardState.hpp"
#include "LegalMoveGenerator.hpp"
#include "PseudoLegalMoveGenerator.hpp"
#include "AttackDetector.hpp"
#include "Bitboard.hpp"


namespace {
	constexpr Move PROMOTION_FLAG = Move{ 1 } << 14;
	constexpr Move CAPTURE_FLAG = Move{ 1 } << 18;

	//move ordering bands: PV move, hash move, captures (MVV-LVA inside the band), killer moves, then quiet moves by history score
	constexpr int PV_MOVE_SCORE = 3'000'000;
	constexpr int HASH_MOVE_SCORE = 2'000'000;
	constexpr int CAPTURE_BONUS = 1'000'000;
	constexpr int FIRST_KILLER_BONUS = 900'000;
	constexpr int SECOND_KILLER_BONUS = 800'000;
	constexpr int MAX_HISTORY_SCORE = 700'000;	//history can't climb into the killer band
	constexpr int NO_KILLER_PLY = -1;

	//smallest step the evaluation makes (1 centipawn): a window this wide only answers "better than x or not?"
	constexpr EvalValue NULL_WINDOW = 0.01f;

	//null move pruning only pays off with some depth left below the pass
	constexpr int NULL_MOVE_MIN_DEPTH = 3;

	//late move reductions: the first moves of the ordering are searched at full depth, later quiet ones shallower
	constexpr int LMR_FULL_DEPTH_MOVES = 3;
	constexpr int LMR_MIN_DEPTH = 3;
	constexpr int LMR_DEEPER_AFTER_MOVES = 8;	//really late moves get reduced by 2 plies instead of 1

	//only pawns (and the king) left: zugzwang is common, so passing would lie about the position
	bool hasPiecesBesidesPawns(const Position& pos, Color color) {
		return (pos.pieces[color][KNIGHT] | pos.pieces[color][BISHOP]
			| pos.pieces[color][ROOK] | pos.pieces[color][QUEEN]) != 0;
	}

	bool isCapture(Move m) {
		return (m & CAPTURE_FLAG) != 0;
	}

	PieceType pieceTypeAt(const Position& pos, Color color, Square sq) {
		for (int type = PAWN; type <= KING; ++type)
			if (pos.pieces[color][type] & BB::oneSquareBB(sq))
				return static_cast<PieceType>(type);
		return NONE;
	}

	//most material a capture can win, in pawns: the victim, plus the upgrade if the capturing pawn promotes
	EvalValue captureGain(Move m, const Position& pos) {
		PieceType victim = pieceTypeAt(pos, !pos.side_to_move, (m >> 6) & 0x3f);
		if (victim == NONE)
			victim = PAWN;	//en passant
		int gain = Evaluator::MATERIAL[victim];
		if (m & PROMOTION_FLAG)
			gain += Evaluator::MATERIAL[QUEEN] - Evaluator::MATERIAL[PAWN];
		return static_cast<EvalValue>(gain) / 100.0f;
	}

	//@return: whether m was made (if not, the board is unchanged)
	bool makeMoveIfLegal(BoardState& board, Move m) {
		const Color moving_side = board.getPosition().side_to_move;
		if (isCastlingThroughCheck(m, board.getPosition()))
			return false;

		board.makeMove(m);
		if (isInCheck(moving_side, board.getPosition())) {
			board.unmakeMove();
			return false;
		}
		return true;
	}

	bool bringToFront(MoveList& list, Move m) {
		for (std::size_t i = 0; i < list.count; ++i) {
			if (list.moves[i] != m)
				continue;
			for (std::size_t j = i; j > 0; --j)
				list.moves[j] = list.moves[j - 1];
			list.moves[0] = m;
			return true;
		}
		return false;
	}

	//gets the best of the moves that are left to position next and returns it. Called once per move that is really tried:
	//after a cutoff, the rest of the list never had to be sorted
	Move pickNextMove(MoveList& list, int scores[], std::size_t next) {
		std::size_t best = next;
		for (std::size_t i = next + 1; i < list.count; ++i)
			if (scores[i] > scores[best]) best = i;

		//shift instead of swap: moves with the same score stay in the order they were generated
		const Move move = list.moves[best];
		const int score = scores[best];
		for (std::size_t i = best; i > next; --i) {
			list.moves[i] = list.moves[i - 1];
			scores[i] = scores[i - 1];
		}
		list.moves[next] = move;
		scores[next] = score;
		return move;
	}

	//@return: whether m is in the list
	bool setScore(const MoveList& list, int scores[], Move m, int score) {
		for (std::size_t i = 0; i < list.count; ++i) {
			if (list.moves[i] != m)
				continue;
			scores[i] = score;
			return true;
		}
		return false;
	}

	void removeMoves(MoveList& list, const std::vector<Move>& unwanted) {
		Move* const end = std::remove_if(list.moves, list.moves + list.count, [&](Move move) {
			return std::find(unwanted.begin(), unwanted.end(), move) != unwanted.end();
		});
		list.count = static_cast<std::size_t>(end - list.moves);
	}

	void sortByScore(MoveList& list, EvalValue scores[]) {
		for (std::size_t i = 1; i < list.count; ++i) {
			const Move move = list.moves[i];
			const EvalValue score = scores[i];
			std::size_t j = i;
			for (; j > 0 && scores[j - 1] < score; --j) {
				list.moves[j] = list.moves[j - 1];
				scores[j] = scores[j - 1];
			}
			list.moves[j] = move;
			scores[j] = score;
		}
	}

	//same threshold as the mate check in searchPosition
	constexpr EvalValue MATE_THRESHOLD = -SearchLimits::MATE - SearchLimits::MAX_DEPTH;

	EvalValue scoreToTT(EvalValue score, int ply) {
		if (score >= MATE_THRESHOLD)  return score + ply;
		if (score <= -MATE_THRESHOLD) return score - ply;
		return score;
	}
	EvalValue scoreFromTT(EvalValue score, int ply) {
		if (score >= MATE_THRESHOLD)  return score - ply;
		if (score <= -MATE_THRESHOLD) return score + ply;
		return score;
	}
}//!namespace

void Searcher::setStopSearchFlag() {
	stopSearchFlag = true;
}

bool Searcher::shouldStop() {
	if (stopped)
		return true;
	if (stopSearchFlag.load(std::memory_order_relaxed)) {
		stopped = true;
		return true;
	}
	if ((++nodeCount & 2047) != 0)		//the clock is only checked every 2048 nodes
		return false;
	if ((limits.maxNodes != SearchLimits::NO_SEARCH_NODE_LIMIT && nodeCount >= limits.maxNodes)
		|| (hasDeadline && std::chrono::steady_clock::now() >= deadline)) {
		stopped = true;		//only this search: the outside flag stays as it is
		return true;
	}
	return false;
}

//move raised alpha at ply: my best line == [move + my child's best line]
void Searcher::storePv(int ply, Move move) {
	pvTable[ply][ply] = move;
	for (int k = ply + 1; k < pvLength[ply + 1]; ++k)
		pvTable[ply][k] = pvTable[ply + 1][k];
	pvLength[ply] = pvLength[ply + 1];
}

int Searcher::moveOrderScore(Move m, const Position& pos, int ply) {
	if (isCapture(m)) {
		PieceType victim = pieceTypeAt(pos, !pos.side_to_move, (m >> 6) & 0x3f);
		if (victim == NONE)
			victim = PAWN;	//en passant: the destination square is empty
		const PieceType attacker = pieceTypeAt(pos, pos.side_to_move, m & 0x3f);
		return CAPTURE_BONUS + (victim + 1) * 8 - attacker;	//MVV-LVA
	}

	//quiet move
	if (ply != NO_KILLER_PLY) {
		if (m == killerMoves[ply][0]) return FIRST_KILLER_BONUS;
		if (m == killerMoves[ply][1]) return SECOND_KILLER_BONUS;
	}
	return std::min(historyScores[pos.side_to_move][m & 0x3f][(m >> 6) & 0x3f], MAX_HISTORY_SCORE);
}

//a quiet move just refuted this node: remember it for the siblings (killer) and for everywhere else (history)
void Searcher::rememberQuietCutoff(Move m, int ply, int remaining_depth, Color side) {
	if (killerMoves[ply][0] != m) {
		killerMoves[ply][1] = killerMoves[ply][0];
		killerMoves[ply][0] = m;
	}
	int& history = historyScores[side][m & 0x3f][(m >> 6) & 0x3f];
	history += remaining_depth * remaining_depth;	//deep cutoffs count more
	if (history > MAX_HISTORY_SCORE)	//long searches: halve everything, keeps the order and never overflows
		for (auto& per_side : historyScores)
			for (auto& per_from : per_side)
				for (int& h : per_from)
					h /= 2;
}

void Searcher::scoreMoves(const MoveList& list, const Position& pos, int ply, int scores[]) {
	for (std::size_t i = 0; i < list.count; ++i)
		scores[i] = moveOrderScore(list.moves[i], pos, ply);
}

//sorts the whole list at once, only worth it when every move gets searched anyway (root)
void Searcher::orderMoves(MoveList& list, const Position& pos, int ply) {
	int scores[MAX_MOVES];
	scoreMoves(list, pos, ply, scores);
	for (std::size_t i = 0; i < list.count; ++i)
		pickNextMove(list, scores, i);
}


//"I" refers to the view of the currently examined player
// -> not necessarily the player to move (at root level)!
EvalValue Searcher::recursiveSearch(SearchInfo current_info) {

	const int ply = current_info.currentDepth;
	pvLength[ply] = ply;

	if (shouldStop())
		return 0.0f;

	//am I a leaf vertex?
	if (current_info.remainingDepth == 0)
		return quiescenceRecursiveSearch(current_info);

	//guess I'll have to do the work if im here
	//...
	//is it a draw? (checked before the moves: a mate on the 100th halfmove counts as a draw here)
	if (board.getDrawStatus().reason != GameEndingReason::NONE)
		return static_cast<EvalValue>(0.0f);

	const std::uint64_t key = board.getPosition().hash_key;
	const EvalValue original_alpha = current_info.minGuaranteedScore;
	const TTEntry* entry = tt.probe(key);

	if (entry && entry->depth >= current_info.remainingDepth) {
		const EvalValue tt_score = scoreFromTT(entry->score, ply);
		//only if the stored result PROVES high/low fail -> TT cutoffs!
		if (entry->bound != Bound::UPPER && tt_score >= current_info.mostAllowedScore)
			return current_info.mostAllowedScore;
		if (entry->bound != Bound::LOWER && tt_score <= current_info.minGuaranteedScore)
			return current_info.minGuaranteedScore;
	}

	const Move tt_move = entry ? entry->best_move : 0;
	const bool in_check = isInCheck(board.getPosition().side_to_move, board.getPosition());

	//null move pruning: if I could pass and my opponent STILL can't get below beta with a shallower search,
	//then any real move is at least as good (outside of zugzwang): cut the node without trying a single move
	if (!in_check && ply > 0 && !followingPv
		&& current_info.remainingDepth >= NULL_MOVE_MIN_DEPTH
		&& std::abs(current_info.mostAllowedScore) < MATE_THRESHOLD	//no mate proofs from a pass
		&& hasPiecesBesidesPawns(board.getPosition(), board.getPosition().side_to_move)
		&& evaluator.overallScore(board.getPosition()) >= current_info.mostAllowedScore) {	//only try it when I'm already doing well

		const int reduction = current_info.remainingDepth >= 6 ? 3 : 2;
		SearchInfo null_child = {
			std::max(0, current_info.remainingDepth - 1 - reduction),
			ply + 1,
			- current_info.mostAllowedScore,				//null window right at beta:
			- current_info.mostAllowedScore + NULL_WINDOW	//only "does it fail high?" matters
		};

		SearchObserver* const hidden_observer = observer;	//a pass isn't a move: keep it out of the recorded tree
		observer = nullptr;
		board.makeNullMove();
		const EvalValue null_score = - recursiveSearch(null_child);
		board.unmakeMove();
		observer = hidden_observer;

		if (stopped)
			return 0.0f;
		if (null_score >= current_info.mostAllowedScore)
			return current_info.mostAllowedScore;
	}

	//pseudo-legal moves, legality is only checked when a move is actually tried
	MoveList moves = getPseudoLegalMovesInPosition(board.getPosition());
	int scores[MAX_MOVES];
	scoreMoves(moves, board.getPosition(), ply, scores);

	//hashed best move first
	if (tt_move != 0)
		setScore(moves, scores, tt_move, HASH_MOVE_SCORE);

	//previous PV even before that
	if (followingPv)
		followingPv = ply < previousPvLength && setScore(moves, scores, previousPv[ply], PV_MOVE_SCORE);
	bool found_legal_move = false;

	Move best_move = 0;
	int moves_tried = 0;
	for (std::size_t i = 0; i < moves.count; ++i) {
		const Move move = pickNextMove(moves, scores, i);
		if (!makeMoveIfLegal(board, move))
			continue;
		found_legal_move = true;
		++moves_tried;

		SearchInfo child_node = {
			current_info.remainingDepth -1,
			current_info.currentDepth +1,
			- current_info.mostAllowedScore,		//new alpha = -beta
			- current_info.minGuaranteedScore		//and vice versa
		};

		//late, quiet, unforcing moves are probably bad (the ordering didn't like them): look at them shallower first
		int reduction = 0;
		if (moves_tried > LMR_FULL_DEPTH_MOVES
			&& current_info.remainingDepth >= LMR_MIN_DEPTH
			&& !in_check
			&& !isCapture(move) && !(move & PROMOTION_FLAG)
			&& move != killerMoves[ply][0] && move != killerMoves[ply][1]
			&& !isInCheck(board.getPosition().side_to_move, board.getPosition()))	//the move doesn't give check
			reduction = moves_tried > LMR_DEEPER_AFTER_MOVES ? 2 : 1;

		//And way dooooown we goo
		if (observer) observer->enterNode(move, child_node);
		EvalValue search_result = searchChild(current_info, moves_tried == 1, reduction);
		if (observer && !stopped) observer->leaveNode(search_result);	//after a stop the score is garbage

		board.unmakeMove();
		followingPv = false;
		if (stopped)
			return 0.0f;	//time's up: unwind right away instead of starting the remaining moves just to abort them

		//is the move so good my opponent won't allow it?
		// -> stop right here
		// (beta cutoff)
		if (search_result >= current_info.mostAllowedScore) {
			if (!stopped && !isCapture(move))
				rememberQuietCutoff(move, ply, current_info.remainingDepth, board.getPosition().side_to_move);
			if (!stopped)
				tt.store(key, move, scoreToTT(current_info.mostAllowedScore, ply), 
					current_info.remainingDepth, Bound::LOWER);

			return current_info.mostAllowedScore;
		}

		//is this my best move so far?
		// -> raise alpha, keep searching
		if (search_result > current_info.minGuaranteedScore) {
			current_info.minGuaranteedScore = search_result;
			storePv(ply, move);		//PV is the last time we raised our alpha
			best_move = move;		//hash alpha raising move
		}
	}

	//no legal move at all: did I get checkmated, or is it stalemate?
	if (!found_legal_move) {
		const Position& pos = board.getPosition();
		if (isInCheck(pos.side_to_move, pos))
			return static_cast<EvalValue>(SearchLimits::MATE + current_info.currentDepth);
		return static_cast<EvalValue>(0.0f);
	}
	if (!stopped) {	//garbage zeroes must not make it into the final tree!
		const Bound bound = current_info.minGuaranteedScore > original_alpha ? Bound::EXACT : Bound::UPPER;
		//fail low: no move was best, so keep the old TT move as a hint
		tt.store(key, best_move != 0 ? best_move : tt_move, 
			scoreToTT(current_info.minGuaranteedScore, ply), current_info.remainingDepth, bound);
	}

	return current_info.minGuaranteedScore;
}

//searches the move that was just made, from the view of the parent (the score comes back already negated)
//
//principal variation search (PVS): after the first move, every move is only asked "are you better than my best
//so far (alpha)?" with a null window, which is much cheaper than finding out its exact score. With good move
//ordering the answer is almost always "no". If it's "yes", the move gets searched again with the real window.
//
//late move reductions (LMR): a reduced move is first searched [reduction] plies shallower. If that shallow look
//beats alpha, the move gets a second chance at full depth before anything else is believed.
EvalValue Searcher::searchChild(const SearchInfo& parent, bool first_move, int reduction) {
	const EvalValue alpha = parent.minGuaranteedScore;
	const EvalValue beta = parent.mostAllowedScore;
	const int depth = parent.remainingDepth - 1;
	const int ply = parent.currentDepth + 1;

	if (first_move)		//probably the best move: full window right away
		return - recursiveSearch({ depth, ply, -beta, -alpha });

	EvalValue score = - recursiveSearch({ depth - reduction, ply, -alpha - NULL_WINDOW, -alpha });
	if (!stopped && reduction > 0 && score > alpha)		//reduced move surprised: full depth, still null window
		score = - recursiveSearch({ depth, ply, -alpha - NULL_WINDOW, -alpha });
	if (!stopped && score > alpha && score < beta)		//it really beats alpha: get its exact score
		score = - recursiveSearch({ depth, ply, -beta, -alpha });
	return score;
}

EvalValue Searcher::quiescenceRecursiveSearch(SearchInfo node) {
	EvalValue stand_pat = evaluator.overallScore(board.getPosition());
	if (shouldStop())
		return stand_pat;

	//remainingDepth counts on below 0 in here: -remainingDepth = plies of captures since the horizon
	if (-node.remainingDepth >= maxQuiescenceDepth)
		return stand_pat;

	//stand pat: I don't HAVE to capture
	if (stand_pat >= node.mostAllowedScore)
		return node.mostAllowedScore;
	if (stand_pat > node.minGuaranteedScore)
		node.minGuaranteedScore = stand_pat;

	MoveList moves = getPseudoLegalCapturesInPosition(board.getPosition());
	int scores[MAX_MOVES];
	scoreMoves(moves, board.getPosition(), NO_KILLER_PLY, scores);

	for (std::size_t i = 0; i < moves.count; ++i) {

		const Move move = pickNextMove(moves, scores, i);

		//delta pruning: even if I got this piece for free (plus some positional slack), would it lift me to alpha?
		//if not, the capture is just noise down here
		if (stand_pat + captureGain(move, board.getPosition()) + SearchLimits::NOISY_MOVE_MINIMUM_DELTA
			< node.minGuaranteedScore)
			continue;

		if (!makeMoveIfLegal(board, move))
			continue;

		SearchInfo child = { node.remainingDepth - 1, node.currentDepth + 1,
			-node.mostAllowedScore, -node.minGuaranteedScore };
		if (observer) observer->enterNode(move, child);
		EvalValue score = -quiescenceRecursiveSearch(child);
		if (observer && !stopped) observer->leaveNode(score);

		board.unmakeMove();
		if (stopped)
			return 0.0f;	//same as in recursiveSearch: unwind right away

		if (score >= node.mostAllowedScore) 
			return node.mostAllowedScore;

		if (score > node.minGuaranteedScore) 
			node.minGuaranteedScore = score;
	}
	return node.minGuaranteedScore;
}

//@return: false if stopped early
bool Searcher::searchRootIteration(MoveList& root_moves, EvalValue root_scores[], int depth, SearchResult& out) {
	EvalValue best_score = SearchLimits::MINUS_INFINITY;
	Move best_move = 0;
	pvLength[0] = 0;
	followingPv = previousPvLength > 0;		//root_moves[0] == previousPv[0], see searchPosition

	for (std::size_t i = 0; i < root_moves.count; ++i) {
		const Move move = root_moves.moves[i];
		board.makeMove(move);

		SearchInfo first_child = { depth - 1, 1, -SearchLimits::PLUS_INFINITY, -best_score };
		const SearchInfo root = { depth, 0, best_score, SearchLimits::PLUS_INFINITY };

		if (observer) observer->enterNode(move, first_child);
		EvalValue search_result = searchChild(root, i == 0, 0);	//PVS at the root too, no reductions
		if (observer && !stopped) observer->leaveNode(search_result);

		board.unmakeMove();
		followingPv = false;

		if (stopped)
			break;		//this move's score is garbage

		root_scores[i] = search_result;
		if (search_result > best_score) {
			best_score = search_result;
			best_move = move;
			storePv(0, move);
		}
	}

	if (best_move != 0) {
		out.bestMove = best_move;
		out.evaluation = best_score;
		out.calculatedDepth = depth;
		out.previousPrincipalVariation.assign(pvTable[0], pvTable[0] + pvLength[0]);
	}
	return !stopped;
}


SearchResult Searcher::searchPosition(BoardState& board, LegalMoveGenerator& gen,
	Evaluator& eval, int depth, int64_t max_time_ms) {
	
	const int target_depth = std::clamp(depth, 1, SearchLimits::ITERATIVE_DEEPENING);

	stopped = false;	//the outside flag is NOT cleared here: a stop that comes before the search starts still counts
	nodeCount = 0;
	tt.clear();
	std::fill(&killerMoves[0][0], &killerMoves[0][0] + MAX_PLIES * 2, Move{ 0 });	//fresh per search, so it stays deterministic
	std::fill(&historyScores[0][0][0], &historyScores[0][0][0] + 2 * 64 * 64, 0);

	previousPvLength = 0;
	followingPv = false;
	hasDeadline = max_time_ms != SearchLimits::NO_SEARCH_TIME_LIMIT;
	if (hasDeadline) deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(max_time_ms);

	this->board = board;
	this->generator = gen;
	this->evaluator = eval;

	const Position& pos = this->board.getPosition();
	MoveList root_moves = generator.generateLegalMovesInPosition(pos, this->board);
	removeMoves(root_moves, skippedRootMoves);
	orderMoves(root_moves, pos, NO_KILLER_PLY);

	EvalValue root_scores[MAX_MOVES];
	SearchResult result;
	if (root_moves.count > 0)
		result.bestMove = root_moves.moves[0];	//fallback if even depth 1 gets stopped

	const bool open_ended = target_depth == SearchLimits::ITERATIVE_DEEPENING;
	SearchObserver* const saved_observer = observer;

	for (int d = 1; d <= target_depth; ++d) {
		observer = (open_ended || d == target_depth) ? saved_observer : nullptr;
		if (open_ended && observer)
			observer->beginIteration(d);

		if (!searchRootIteration(root_moves, root_scores, d, result))
			break;

		//hand this iteration's knowledge to the next one
		sortByScore(root_moves, root_scores);
		bringToFront(root_moves, result.bestMove);
		previousPvLength = static_cast<int>(result.previousPrincipalVariation.size());
		std::copy(result.previousPrincipalVariation.begin(), result.previousPrincipalVariation.end(), previousPv);

		//a forced mate doesn't get better with more depth (at least how I understand chess)
		if (std::abs(result.evaluation) >= -SearchLimits::MATE - SearchLimits::MAX_DEPTH)
			break;
	}
	observer = saved_observer;
	return result;
}

SearchResult Searcher::searchAlternatives(BoardState& board, LegalMoveGenerator& gen,
	Evaluator& eval, int depth, int64_t max_time_ms, const std::vector<Move>& skipped_moves) {

	skippedRootMoves = skipped_moves;
	const SearchResult result = searchPosition(board, gen, eval, depth, max_time_ms);
	skippedRootMoves.clear();
	return result;
}
