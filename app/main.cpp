#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <functional>
#include <string>
#include <thread>
#include <vector>
#include <iostream>

#include <QApplication>
#include <QString>
#include <QTimer>

#include "DataTypes.hpp"

#include "AttackDetector.hpp"
#include "AttackTables.hpp"
#include "BoardState.hpp"
#include "Doorman.hpp"
#include "Fen.hpp"
#include "GameLibrary.hpp"
#include "InsightBuilder.hpp"
#include "LegalMoveGenerator.hpp"
#include "MoveBits.hpp"
#include "MainWindow.hpp"
#include "MoveNotation.hpp"
#include "RheaVersion.hpp"
#include "TutorialOverlay.hpp"

#include "Evaluator.hpp"
#include "Searcher.hpp"
#include "SearchRecorder.hpp"
#include "SearchTreeModel.hpp"

//temporary includes -----------------

//------------------------------------

namespace {

bool containsMove(const MoveList& moves, Move move) {
	const Move* end = moves.moves + moves.count;
	return std::find(moves.moves, end, move) != end;
}


void replayMoves(BoardState& board, const Position& root, const std::vector<Move>& moves) {
	board.setPosition(root);
	for (Move move : moves) {
		board.makeMove(move);
	}
}

struct ControlValues {
	SquareValues values{};
	float balance = 0;
};

//placeholder: generate simple values for the eval square (piece value + weighted attacks)
//looked at further down the engine's best line by showBestLineValues()
ControlValues computeControlValues(BoardState& board, LegalMoveGenerator& generator) {
	constexpr float PIECE_VALUES[] = {2, 5, 6, 10, 18};
	const Position position = board.getPosition();	//copy: the generator makes and unmakes moves on board
	SquareValues values{};
	for (Square square = 0; square < 64; ++square) {
		const Bitboard bit = Bitboard{1} << square;
		for (int type = PAWN; type < KING; ++type) {
			if (position.pieces[WHITE][type] & bit) values[square] += PIECE_VALUES[type];
			if (position.pieces[BLACK][type] & bit) values[square] -= PIECE_VALUES[type];
		}
	}
	const auto getType = [&](Color color, Square square) {
		for (int type = PAWN; type < KING; ++type) {
			if (position.pieces[color][type] & (Bitboard{1} << square)) return type;
		}
		return static_cast<int>(KING);
	};
	const auto getValue = [&](int type) { return type < KING ? PIECE_VALUES[type] : 0.0f; };
	for (Square square = 0; square < 64; ++square) {
		for (Color color : {WHITE, BLACK}) {
			const float sign = color == WHITE ? 1.0f : -1.0f;
			for (Bitboard attackers = attackersToSquare(square, color, position); attackers != 0; attackers &= attackers - 1) {
				values[square] += sign * getValue(getType(color, static_cast<Square>(std::countr_zero(attackers))));
			}
		}
	}
	const MoveList moves = generator.generateLegalMovesInPosition(position, board);
	const float pushSign = position.side_to_move == WHITE ? 1.0f : -1.0f;
	for (std::size_t index = 0; index < moves.count; ++index) {
		const Square source = moveBits::getSource(moves.moves[index]);
		const Square destination = moveBits::getDestination(moves.moves[index]);
		if (getType(position.side_to_move, source) == PAWN && moveBits::getFile(source) == moveBits::getFile(destination)) {
			values[destination] += pushSign * PIECE_VALUES[PAWN];
		}
	}

	//overall balance for the map's tilt: relative material difference, (white - black) / (white + black) in [-1, 1]
	//(the plain ratio white / black would explode once a side has only its king left)
	//the emptier the board, the more a material lead decides, so the balance is boosted towards the endgame
	constexpr float START_MATERIAL = 2 * (8 * PIECE_VALUES[PAWN] + 2 * PIECE_VALUES[KNIGHT] + 2 * PIECE_VALUES[BISHOP]
		+ 2 * PIECE_VALUES[ROOK] + PIECE_VALUES[QUEEN]);
	constexpr float ENDGAME_BOOST = 2.0f;	//balance multiplier = 1 + ENDGAME_BOOST * emptiness, so up to 3x on a bare board
	float material[2] = {0, 0};
	for (Color color : {WHITE, BLACK}) {
		for (int type = PAWN; type < KING; ++type) {
			material[color] += PIECE_VALUES[type] * std::popcount(position.pieces[color][type]);
		}
	}
	const float total = material[WHITE] + material[BLACK];
	const float relative = total > 0 ? (material[WHITE] - material[BLACK]) / total : 0.0f;
	const float emptiness = 1 - std::min(total / START_MATERIAL, 1.0f);
	return {values, relative * (1 + ENDGAME_BOOST * emptiness)};
}

void showDemoValues(Doorman& doorman, BoardState& board, LegalMoveGenerator& generator) {
	const ControlValues control = computeControlValues(board, generator);
	doorman.setSquareValues(control.values, control.balance);
}

//the engine's best line in a search state, quiescence captures included
std::vector<Move> getBestLine(const std::shared_ptr<const SearchSnapshot>& snapshot) {
	const SearchTreeModel model(snapshot, nullptr);
	std::vector<Move> line;
	for (const std::vector<int>* part : {&model.getBestLine(), &model.getQuiescenceTail()}) {
		for (int node : *part) {
			line.push_back(model.getNode(node).move);
		}
	}
	return line;
}

//the board control tint for the position controlDepth plies down the engine's best line (quiescence captures included),
//softly blended with the positions right before and after it so it doesn't jump with every ply; a line shorter than
//controlDepth (or CONTROL_TRACK_DEPTH) shows its end. Nothing is searched or evaluated for this: each position on the
//line gets the same vector as the current one, the vectors are averaged with these weights, then drawn as usual
//	NEIGHBOUR_WEIGHT	the plies right before and after the chosen one, the chosen one counts 1
//	UNSETTLED_FACTOR	a position whose next move on the line is a capture is mid-exchange and counts this much less,
//						the position after the capture takes over
//offset: plies of the line already played on the board (the user followed the engine's prediction), counted from there
void showBestLineValues(Doorman& doorman, const std::shared_ptr<const SearchSnapshot>& snapshot, const LegalMoveGenerator& generator,
	int controlDepth, int offset) {
	constexpr float NEIGHBOUR_WEIGHT = 0.3f;
	constexpr float UNSETTLED_FACTOR = 0.35f;

	const std::vector<Move> line = getBestLine(snapshot);
	const std::size_t center = std::min(static_cast<std::size_t>(std::max(offset, 0) + std::max(controlDepth, 0)), line.size());
	const std::size_t first = center > 0 ? center - 1 : 0;
	const std::size_t last = std::min(center + 1, line.size());

	BoardState board = snapshot->root;
	LegalMoveGenerator lineGenerator = generator;
	ControlValues mixed;
	float totalWeight = 0;
	for (std::size_t ply = 0; ply <= last; ++ply) {
		if (ply >= first) {
			float weight = ply == center ? 1.0f : NEIGHBOUR_WEIGHT;
			if (ply < line.size() && moveBits::isCapture(line[ply])) weight *= UNSETTLED_FACTOR;
			const ControlValues control = computeControlValues(board, lineGenerator);
			for (std::size_t square = 0; square < control.values.size(); ++square) {
				mixed.values[square] += weight * control.values[square];
			}
			mixed.balance += weight * control.balance;
			totalWeight += weight;
		}
		if (ply < line.size() && ply < last) {
			board.makeMove(line[ply]);
		}
	}
	for (float& value : mixed.values) value /= totalWeight;
	doorman.setSquareValues(mixed.values, mixed.balance / totalWeight);
}

int criterionSquaresFromEvalValue(EvalValue score) {
	constexpr EvalValue LIMITS[] = { 0.9f, 3.0f, 5.0f };
	int crit_sq = 0;
	for (EvalValue current_limit : LIMITS) {
		if (std::abs(score) >= current_limit)
			crit_sq++;
	}
	return score < 0 ? -crit_sq : crit_sq;
}

//the evaluator's criteria; the overall score comes from the engine's search instead, see showSearchScore()
void showEvaluation(Doorman& dm, const BoardState& state, Evaluator& eval) {
	const Position& pos = state.getPosition();
	EvalValue weighted_material = eval.weightedMaterial(pos);

	if (pos.side_to_move == BLACK) {
		weighted_material = -weighted_material;
	}
	
	dm.setCriterion(EvalCriterion::WEIGHTED_MATERIAL, criterionSquaresFromEvalValue(weighted_material));
}

//a search score (view of the side to move) as the overall card's centipawns or mate, from white's view
void showSearchScore(Doorman& doorman, EvalValue score, Color sideToMove) {
	constexpr EvalValue MATE_THRESHOLD = 900.0f;	//|score| above this is a mate, see SearchLimits::MATE
	const EvalValue white = sideToMove == WHITE ? score : -score;
	if (std::abs(white) >= MATE_THRESHOLD && std::abs(white) <= -SearchLimits::MATE) {
		const int plies = static_cast<int>(std::lround(-SearchLimits::MATE - std::abs(white)));
		const int moves = (plies + 1) / 2;
		doorman.setOverallMate(white > 0 ? moves : -moves);
		return;
	}
	doorman.setOverallCentipawns(static_cast<int>(std::lround(white * 100)));
}

//analysis with arrows drawn: only the moves the user drew are searched, each from the position after it, one ply
//less deep. The searcher can't restrict its root moves, so the root is done here; the recorder is told about it
//like the searcher would, so the search window shows the same tree shape
//deadline: a timed search's end, nullopt for none. @return: nullopt if stopped (time up or stop flag) before all
//candidates were searched, the observer then didn't get the cut-off candidate's leaveNode
std::optional<SearchResult> searchCandidatesToDepth(Searcher& searcher, SearchObserver& observer, BoardState& board,
	LegalMoveGenerator& generator, Evaluator& evaluator, int depth, const std::vector<Move>& candidates,
	std::optional<std::chrono::steady_clock::time_point> deadline) {
	SearchResult best{0, SearchLimits::MINUS_INFINITY, depth};
	for (Move move : candidates) {
		std::int64_t timeMs = SearchLimits::NO_SEARCH_TIME_LIMIT;
		if (deadline) {
			const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(*deadline - std::chrono::steady_clock::now()).count();
			if (left <= 0) {
				return std::nullopt;
			}
			timeMs = left;
		}
		if (searcher.isStopRequested()) {
			return std::nullopt;
		}
		const SearchInfo info{depth - 1, 1, -SearchLimits::PLUS_INFINITY, -best.evaluation, std::nullopt};
		observer.enterNode(move, info);
		board.makeMove(move);
		const Position position = board.getPosition();	//copy: the generator makes and unmakes moves on board
		const GameStatus status = board.getGameStatus(generator.generateLegalMovesInPosition(position, board));
		EvalValue score = 0;
		if (status.result == GameResult::WHITE_WIN || status.result == GameResult::BLACK_WIN) {
			score = -(SearchLimits::MATE + 1);	//the opponent is mated right away
		} else if (status.reason != GameEndingReason::NONE) {
			score = 0;
		} else if (depth <= 1) {
			score = -evaluator.overallScore(position);
		} else {
			score = -searcher.searchPosition(board, generator, evaluator, depth - 1, timeMs).evaluation;
			if (searcher.wasStopped()) {
				board.unmakeMove();
				return std::nullopt;
			}
		}
		board.unmakeMove();
		observer.leaveNode(score);
		if (score > best.evaluation) {
			best.bestMove = move;
			best.evaluation = score;
		}
	}
	return best;
}

//deepens ply by ply like the searcher does, up to the fixed depth or until the time is up, and keeps the deepest
//iteration that got through all candidates (each iteration is reported, so the GUI can show which depth is running)
SearchResult searchCandidates(Searcher& searcher, SearchObserver& observer, BoardState board, LegalMoveGenerator generator,
	Evaluator evaluator, const EngineSearchLimit& limit, const std::vector<Move>& candidates) {
	std::optional<std::chrono::steady_clock::time_point> deadline;
	if (limit.hasTime()) {
		deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(limit.timeMs);
	}
	const int lastDepth = limit.hasDepth() ? std::clamp(limit.depth, 1, SearchLimits::MAX_DEPTH) : SearchLimits::MAX_DEPTH;
	SearchResult best{candidates.front(), SearchLimits::MINUS_INFINITY, 0};
	for (int depth = 1; depth <= lastDepth; ++depth) {
		observer.beginIteration(depth);
		const std::optional<SearchResult> iteration = searchCandidatesToDepth(searcher, observer, board, generator, evaluator,
			depth, candidates, deadline);
		if (!iteration) {
			break;
		}
		best = *iteration;
		if (std::abs(best.evaluation) >= -SearchLimits::MATE - SearchLimits::MAX_DEPTH) {
			break;	//a forced mate doesn't change with more depth
		}
	}
	return best;
}

//a fixed depth through the iterative deepening: the searcher only reports every iteration (beginIteration) when it
//runs open-ended, so a fixed-depth search runs open-ended and this stops it once the iteration after the wanted depth
//begins. That iteration ends at its first node and nothing of it is passed on, so the recorder sees exactly
//iterations 1 to the depth and the result is the depth's own. Everything else goes straight through
class DepthLimitObserver : public SearchObserver {
public:
	DepthLimitObserver(SearchObserver& target, Searcher& searcher) : target(target), searcher(searcher) {}

	//GUI thread, before the search thread starts; 0 = no limit (timed searches, the candidate searches)
	void arm(int depthLimit) {
		limit = depthLimit;
		done = false;
	}

	void enterNode(Move move, const SearchInfo& childInfo) override {
		if (!done) {
			target.enterNode(move, childInfo);
		}
	}
	void leaveNode(EvalValue score) override {
		if (!done) {
			target.leaveNode(score);
		}
	}
	void beginIteration(int depth) override {
		if (done) {
			return;
		}
		if (limit > 0 && depth > limit) {
			done = true;
			searcher.setStopSearchFlag();	//cleared again before the next search starts
			return;
		}
		target.beginIteration(depth);
	}

private:
	SearchObserver& target;
	Searcher& searcher;
	int limit = 0;
	bool done = false;
};

} // !namespace

int main(int argc, char* argv[]) {
	QApplication application(argc, argv);
	QApplication::setApplicationName(SETTINGS_APPLICATION);	//names the data folder the games are saved in
	QApplication::setApplicationVersion(rhea::VERSION);
	initAttackTables();

	Doorman doorman;
	MainWindow window(doorman);
	Evaluator evaluator;

	//core state
	BoardState board;
	board.setStartingPosition();
	const Position startingPosition = board.getPosition();
	Position rootPosition = startingPosition;	//where the move tree starts, another one after "Set up FEN"
	LegalMoveGenerator legalMoveGenerator{};
	MoveList legalMoves{};
	unsigned positionVersion = 0;	//counts changes that outdate a running search (position, arrows drawn), its answer is dropped then
	unsigned scoreVersion = 0;	//the version the overall score was last shown for
	Move engineArrowMove = 0;	//analysis: the engine's best move for that version, drawn if the user wants the arrow
	bool replayingLine = false;	//a line from the search window is being played: no searches in between
	std::vector<Move> playGameMoves;	//the play view's running game, brought back when the view is shown again
	bool treeHoldsPlayGame = true;	//false once another game was loaded into the tree
	bool engineMovePending = false;	//play view: the engine's move is found and flashes, it lands in a moment
	//analysis: the board control tint looks down the engine's best line of lineSnapshot, a settled search state; while
	//the user plays along that line (lineOffset plies so far) it stays and just shifts, so the tint doesn't start over
	//from the bare position after every predicted move. lineNode: the tree node it belongs to now
	std::shared_ptr<const SearchSnapshot> lineSnapshot;
	int lineOffset = 0;
	NodeId lineNode = ROOT_NODE;
	//a new search only replaces the line once it is deeper than the last one got (fixed depth: once it is done), so
	//the tint doesn't run back and forth through the shallow depths
	int settledDepth = 0;
	int reachedDepth = 0;	//the depth the running (or last) analysis search has finished
	PositionScores shownScores;	//analysis: every component and principle of the shown position, calculated once per position
	std::function<void()> requestSearch;	//below: whatever the shown view wants from the engine for the core's position
	std::function<void()> updateInsights;	//below: the "Positional insights" card and what the board shows of it
	InsightHover insightHover;	//the component of the card under the mouse, the board shows its evidence

	doorman.setPosition(board.getPosition());
	showDemoValues(doorman, board, legalMoveGenerator);
	showEvaluation(doorman, board, evaluator);
	doorman.loadPrinciplesFromEngine();

	//the user picked up a piece: show its legal moves
	QObject::connect(&doorman, &Doorman::squareSelected, &doorman, [&](Square square) {
		const Position position = board.getPosition();	//copy: the generator makes and unmakes moves on board
		legalMoves = legalMoveGenerator.generateLegalMovesForSquare(position, square, board);
		doorman.setLegalMoves(legalMoves);
	});

	//premoves only in the play view's running game, for the user's side
	const auto updatePremoveSide = [&] {
		const bool playing = window.getViewMode() == ViewMode::PLAY && window.getPlayGameState() == PlayView::GameState::RUNNING
			&& doorman.getGameStatus().result == GameResult::NONE;
		doorman.setPremoveSide(playing ? std::optional<Color>(window.getPlayUserColor()) : std::nullopt);
	};

	//the board control tint: only in the analysis, and only if the slider isn't off
	const auto updateControlTint = [&] {
		doorman.setControlTintShown(window.getViewMode() == ViewMode::ANALYSIS && window.getControlDepth() > 0);
	};
	//the tint for the core's position: down the best line once a search of it has one, the position itself until then
	const auto showControlValues = [&] {
		if (window.getViewMode() != ViewMode::ANALYSIS || window.getControlDepth() <= 0) {
			return;
		}
		if (lineSnapshot && lineNode == doorman.getCurrentTreeNode()) {
			showBestLineValues(doorman, lineSnapshot, legalMoveGenerator, window.getControlDepth(), lineOffset);
		} else {
			showDemoValues(doorman, board, legalMoveGenerator);
		}
	};

	//rule-based game end of the core's current position
	const auto updateGameStatus = [&] {
		const Position position = board.getPosition();	//copy: the generator makes and unmakes moves on board
		doorman.setGameStatus(board.getGameStatus(legalMoveGenerator.generateLegalMovesInPosition(position, board)));
	};

	const auto updateScores = [&] {
		if (window.getViewMode() == ViewMode::ANALYSIS) {
			shownScores = scorePosition(board.getPosition());
		}
	};

	//the core's position changed: the engine's arrow is outdated right away, the score once a new one is overdue
	const auto onPositionChanged = [&] {
		showControlValues();
		showEvaluation(doorman, board, evaluator);
		updateScores();
		legalMoves.count = 0;
		++positionVersion;
		updateGameStatus();
		doorman.clearEngineAnnotations();
		engineArrowMove = 0;
		updateInsights();
		QTimer::singleShot(300, &doorman, [&, version = positionVersion] {
			if (version == positionVersion && scoreVersion != version && window.getViewMode() == ViewMode::ANALYSIS) {
				doorman.clearOverallEval();
			}
		});
		requestSearch();
	};

	//a verified move, from the user or the engine
	const auto applyMove = [&](Move move) {
		const std::string label = MoveNotation::buildMoveString(move, board.getPosition());	//before the move is made
		bool followsLine = false;	//the move the tint's line expected next
		if (lineSnapshot && lineNode == doorman.getCurrentTreeNode()) {
			const std::vector<Move> line = getBestLine(lineSnapshot);
			followsLine = lineOffset < static_cast<int>(line.size()) && line[static_cast<std::size_t>(lineOffset)] == move;
		}
		board.makeMove(move);
		doorman.playMove(move, label);				//advances or forks the move tree
		doorman.setPosition(board.getPosition());	//the core's position is authoritative
		if (followsLine) {
			++lineOffset;
			lineNode = doorman.getCurrentTreeNode();
		} else {
			lineSnapshot.reset();
		}
		onPositionChanged();

		if (window.getViewMode() != ViewMode::PLAY || window.getPlayGameState() != PlayView::GameState::RUNNING) {
			return;
		}
		playGameMoves = doorman.getMovesToTreeNode(doorman.getCurrentTreeNode());
		//the game in the play view just ended: keep it, then show the result
		const GameStatus status = doorman.getGameStatus();
		if (status.result != GameResult::NONE) {
			const bool userWhite = window.getPlayUserColor() == WHITE;
			const QString engine = QString::fromStdString(rhea::getFullName());	//the version that played, e.g. "Rhea 0.3.0"
			QString error;
			const QString path = window.getGameLibrary().saveGame(playGameMoves, status,
				userWhite ? "Player" : engine, userWhite ? engine : "Player", error);
			if (path.isEmpty()) {
				std::cerr << error.toStdString() << std::endl;
			}
			window.setCurrentGame(path);
			window.showPlayGameOver(status);
			updatePremoveSide();
		}
	};

	//play view: the user's premove, once the engine's move has landed; tried like a user move (only a legal one is
	//played, a promotion asks for the piece), dropped otherwise
	const auto playPremove = [&] {
		const std::optional<Arrow> premove = doorman.takePremove();
		if (!premove || doorman.getGameStatus().result != GameResult::NONE
			|| board.getPosition().side_to_move != window.getPlayUserColor()) {
			return;
		}
		const Position position = board.getPosition();	//copy: the generator makes and unmakes moves on board
		legalMoves = legalMoveGenerator.generateLegalMovesForSquare(position, premove->getSource(), board);
		doorman.setLegalMoves(legalMoves);
		doorman.playPremove(*premove);
	};

	//shows a whole game from rootPosition: in a fresh tree, or following the moves already in the tree
	const auto showGame = [&](const std::vector<Move>& moves, bool freshTree) {
		board.setPosition(rootPosition);
		if (freshTree) {
			lineSnapshot.reset();	//belongs to a node of the old tree
			doorman.clearTree();
			doorman.setTreeOrigin(rootPosition.fullmove_counter, rootPosition.side_to_move);
			window.setSaveEnabled(fen::build(rootPosition) == fen::START);	//PGN files always start there
			doorman.setPosition(board.getPosition());	//into the new root
		} else {
			doorman.setCurrentTreeNode(ROOT_NODE);
		}
		for (Move move : moves) {
			const std::string label = MoveNotation::buildMoveString(move, board.getPosition());
			board.makeMove(move);
			doorman.playMove(move, label);
		}
		doorman.setPosition(board.getPosition());
		onPositionChanged();
	};

	//the user tried a move: only legal moves are played, everything else snaps back
	QObject::connect(&doorman, &Doorman::moveAttempted, &doorman, [&](Move move) {
		if (!containsMove(legalMoves, move)) {
			return;
		}
		applyMove(move);
	});

	//engine: one search at a time, on a copy of the core's board in its own thread so the GUI stays responsive
	//	play view		the engine's side is to move: the answer is played like a user move, the board is locked meanwhile
	//	analysis view	every position is searched: overall score and an arrow for the best move, both live while searching
	//the answer comes back to the GUI thread and is dropped if it is outdated; a request while a search runs is
	//remembered and started afterwards, and if the running search is outdated it gets stopped so that's soon
	//each view has its own search limit: a depth in plies, or a thinking time the engine deepens in (iterative deepening)
	enum class SearchPurpose { PLAY, ANALYSIS };
	Searcher searcher;
	SearchRecorder searchRecorder;	//writes down what the search does, for the search window (W) and the live arrow
	DepthLimitObserver depthLimit(searchRecorder, searcher);	//fixed depths run through every iteration, see there
	searcher.setObserver(&depthLimit);
	window.setSearchRecorder(searchRecorder);
	std::thread searchThread;
	bool engineThinking = false;
	bool searchAgain = false;	//asked again while thinking
	SearchPurpose runningPurpose = SearchPurpose::PLAY;
	unsigned runningVersion = 0;	//the positionVersion the running search answers
	std::vector<Move> searchedCandidates;	//analysis: the moves of the last search, empty for all

	std::optional<PositionScores> comparedScores;	//the position the card compares with, if there is a move to compare
	InsightSource comparedSource = InsightSource::PLAYED;

	//the engine's own annotations: its arrow if the user wants it, or what the component under the mouse is about
	const auto showEngineAnnotations = [&] {
		doorman.clearEngineAnnotations();
		if (window.getViewMode() != ViewMode::ANALYSIS) {
			return;
		}
		bool showArrow = engineArrowMove != 0 && window.isEngineArrowShown();
		if (insightHover.component != ComponentId::COUNT) {
			//a change that hasn't happened yet: the evidence as it would be after the move, next to that move's arrow
			const bool afterMove = insightHover.inChanges && comparedScores && comparedSource != InsightSource::PLAYED;
			doorman.setEvidence(buildEvidence(afterMove ? *comparedScores : shownScores, insightHover.component, insightHover.color));
			showArrow = showArrow && afterMove && comparedSource == InsightSource::SUGGESTED;
		}
		if (showArrow) {
			doorman.setEngineArrows({Arrow(engineArrowMove)});
		}
	};

	const auto showEngineArrow = [&](Move move) {
		if (engineArrowMove != move) {
			engineArrowMove = move;
			showEngineAnnotations();
			updateInsights();
		}
	};

	const auto getViewPurpose = [&] {
		return window.getViewMode() == ViewMode::PLAY ? SearchPurpose::PLAY : SearchPurpose::ANALYSIS;
	};

	//analysis: the legal moves the user drew arrows for
	const auto getCandidates = [&] {
		std::vector<Move> candidates;
		const std::vector<Arrow> arrows = doorman.getUserArrows();
		if (arrows.empty()) {
			return candidates;
		}
		const Position position = board.getPosition();	//copy: the generator makes and unmakes moves on board
		const MoveList legal = legalMoveGenerator.generateLegalMovesInPosition(position, board);
		for (std::size_t index = 0; index < legal.count; ++index) {
			const Move move = legal.moves[index];
			const bool drawn = std::any_of(arrows.begin(), arrows.end(), [move](const Arrow& arrow) {
				return arrow.toMove() == moveBits::getFromTo(move);
			});
			if (drawn) {
				candidates.push_back(move);	//all promotions of an arrow
			}
		}
		return candidates;
	};

	//analysis: the card compares the shown position with the one before the last move, or with the one after the engine's
	//move or after the arrow the user drew last. A new arrow takes over right away, otherwise it is what the user chose
	//many changes can come at once (the target Elo slider switches a dozen principles), so it runs once they are through
	Color insightSide = WHITE;	//the side at the bottom of the board
	InsightSource chosenSource = InsightSource::PLAYED;
	Move dismissedDrawnMove = 0;	//the user chose another move although this one is drawn
	const auto getDrawnMove = [&] {
		const std::vector<Move> candidates = getCandidates();
		const std::vector<Arrow> arrows = doorman.getUserArrows();
		Move drawn = 0;
		for (auto arrow = arrows.rbegin(); arrow != arrows.rend() && drawn == 0; ++arrow) {
			for (Move move : candidates) {
				if (moveBits::getFromTo(move) != arrow->toMove()) continue;
				if (drawn == 0 || (moveBits::isPromotion(move) && moveBits::getPromotionType(move) == QUEEN)) drawn = move;
			}
		}
		return drawn;
	};
	bool insightsPending = false;
	updateInsights = [&] {
		if (insightsPending) {
			return;
		}
		insightsPending = true;
		QTimer::singleShot(0, &doorman, [&] {
			insightsPending = false;
			comparedScores.reset();
			if (window.getViewMode() != ViewMode::ANALYSIS) {
				return;
			}

			//the moves there are to choose from
			std::vector<Move> line = doorman.getMovesToTreeNode(doorman.getCurrentTreeNode());
			const Move playedMove = line.empty() ? 0 : line.back();
			const Move suggestedMove = window.isEngineArrowShown() ? engineArrowMove : 0;
			const Move drawnMove = getDrawnMove();
			if (drawnMove == 0) {
				dismissedDrawnMove = 0;
			}
			BoardState boardBefore;
			std::vector<InsightComparison> comparisons;
			if (playedMove != 0) {
				line.pop_back();
				replayMoves(boardBefore, rootPosition, line);
				comparisons.push_back({InsightSource::PLAYED, MoveNotation::buildMoveString(playedMove, boardBefore.getPosition())});
			}
			if (suggestedMove != 0) {
				comparisons.push_back({InsightSource::SUGGESTED, MoveNotation::buildMoveString(suggestedMove, board.getPosition())});
			}
			if (drawnMove != 0) {
				comparisons.push_back({InsightSource::DRAWN, MoveNotation::buildMoveString(drawnMove, board.getPosition())});
			}

			if (!comparisons.empty()) {
				const InsightSource wanted = drawnMove != 0 && drawnMove != dismissedDrawnMove ? InsightSource::DRAWN : chosenSource;
				auto shown = std::find_if(comparisons.begin(), comparisons.end(),
					[&](const InsightComparison& comparison) { return comparison.source == wanted; });
				if (shown == comparisons.end()) {
					shown = comparisons.begin();
				}
				shown->shown = true;
				comparedSource = shown->source;
				if (comparedSource == InsightSource::PLAYED) {
					comparedScores = scorePosition(boardBefore.getPosition());
				} else {
					BoardState boardAfter = board;
					boardAfter.makeMove(comparedSource == InsightSource::DRAWN ? drawnMove : suggestedMove);
					comparedScores = scorePosition(boardAfter.getPosition());
				}
			}

			EnabledPrinciples enabled{};
			for (const Principle& principle : doorman.getPrinciples()) {
				const auto index = static_cast<std::size_t>(principle.id);
				if (index < enabled.size()) {
					enabled[index] = principle.enabled;
				}
			}
			PositionalInsights insights = buildInsights(shownScores, comparedScores ? &*comparedScores : nullptr,
				comparedSource == InsightSource::PLAYED, enabled, insightSide);
			insights.comparisons = std::move(comparisons);
			doorman.setInsights(insights);
			showEngineAnnotations();
		});
	};

	QObject::connect(&doorman, &Doorman::insightHovered, &doorman, [&](const InsightHover& hover) {
		insightHover = hover;
		showEngineAnnotations();
	});
	QObject::connect(&doorman, &Doorman::insightSourceChosen, &doorman, [&](InsightSource source) {
		dismissedDrawnMove = source == InsightSource::DRAWN ? 0 : getDrawnMove();
		if (source != InsightSource::DRAWN) {
			chosenSource = source;
		}
		updateInsights();
	});

	const auto startSearch = [&](SearchPurpose purpose) {
		if (searchThread.joinable()) {
			searchThread.join();	//the previous search is done already, its answer has arrived
		}
		engineThinking = true;
		searchAgain = false;
		runningPurpose = purpose;
		window.setEngineThinking(true, purpose == SearchPurpose::PLAY ? ViewMode::PLAY : ViewMode::ANALYSIS);
		const unsigned version = positionVersion;
		runningVersion = version;
		const EngineSearchLimit limit = purpose == SearchPurpose::PLAY ? window.getPlaySearchLimit() : window.getAnalysisSearchLimit();
		//the searcher always deepens open-ended, so every iteration shows up (the recorder starts at depth 1 and follows
		//them): until the time is up or until depthLimit stops it after the depth, whichever comes first; with neither
		//(analysis only) until the position changes or "Move now"
		const int depth = SearchLimits::ITERATIVE_DEEPENING;
		const int targetDepth = limit.hasDepth() ? std::clamp(limit.depth, 1, SearchLimits::MAX_DEPTH) : 0;
		const std::int64_t timeMs = limit.hasTime() ? limit.timeMs : SearchLimits::NO_SEARCH_TIME_LIMIT;
		const NodeId origin = doorman.getCurrentTreeNode();
		searchedCandidates = purpose == SearchPurpose::ANALYSIS ? getCandidates() : std::vector<Move>{};
		const int quiescenceDepth = purpose == SearchPurpose::PLAY ? window.getPlayQuiescenceDepth() : window.getAnalysisQuiescenceDepth();
		searcher.setMaxQuiescenceDepth(quiescenceDepth);
		searcher.clearStopSearchFlag();	//here on the GUI thread: a stop that comes right after this still counts
		depthLimit.arm(searchedCandidates.empty() ? targetDepth : 0);	//the candidate search deepens on its own
		if (purpose == SearchPurpose::ANALYSIS) {
			settledDepth = targetDepth > 0 ? targetDepth : reachedDepth;
			reachedDepth = 0;
		}
		searchThread = std::thread([&, version, depth, targetDepth, timeMs, limit, quiescenceDepth, origin, purpose, candidates = searchedCandidates,
			boardCopy = board, generatorCopy = legalMoveGenerator, evaluatorCopy = evaluator]() mutable {
			searchRecorder.begin(boardCopy, targetDepth, origin, version, candidates, quiescenceDepth,
				limit.hasTime() ? limit.timeMs : 0);
			const SearchResult result = candidates.empty()
				? searcher.searchPosition(boardCopy, generatorCopy, evaluatorCopy, depth, timeMs)
				: searchCandidates(searcher, searchRecorder, boardCopy, generatorCopy, evaluatorCopy, limit, candidates);
			searchRecorder.finish(result);
			QMetaObject::invokeMethod(&doorman, [&, version, purpose, result] {
				engineThinking = false;
				window.setEngineThinking(false, ViewMode::ANALYSIS);
				const bool again = searchAgain;
				searchAgain = false;
				const bool current = version == positionVersion && purpose == getViewPurpose();
				if (current && purpose == SearchPurpose::PLAY && result.bestMove != 0) {
					//the piece about to move flashes first, so the user sees where the move came from even without sliding
					//pieces; the move lands while the flash fades, then a premove of the user's follows right away
					constexpr int FLASH_MS = 520;
					constexpr int MOVE_AFTER_MS = 360;
					engineMovePending = true;
					doorman.flashSquare(moveBits::getSource(result.bestMove), FLASH_MS);
					QTimer::singleShot(MOVE_AFTER_MS, &doorman, [&, version, move = result.bestMove] {
						engineMovePending = false;
						if (version != positionVersion || getViewPurpose() != SearchPurpose::PLAY) {
							doorman.flashSquare(NO_SQUARE, 0);
							requestSearch();	//the view or the game changed meanwhile: whatever it wants now
							return;
						}
						applyMove(move);	//unlocks the board again through the game status
						playPremove();
					});
					return;
				}
				if (current && purpose == SearchPurpose::ANALYSIS) {
					showSearchScore(doorman, result.evaluation, board.getPosition().side_to_move);
					scoreVersion = version;
					showEngineArrow(result.bestMove);
					//the board control tint looks down the finished best line now
					const std::shared_ptr<const SearchSnapshot> snapshot = searchRecorder.takeSnapshot(0);
					if (snapshot && snapshot->finished && snapshot->tag == version) {
						reachedDepth = snapshot->depth;
						lineSnapshot = snapshot;
						lineOffset = 0;
						lineNode = doorman.getCurrentTreeNode();
						showControlValues();
					}
				}
				//outdated (position or view changed meanwhile), no move at all, or an analysis
				if (getViewPurpose() == SearchPurpose::PLAY || purpose == SearchPurpose::PLAY) {
					doorman.setBoardInteractive(doorman.getGameStatus().result == GameResult::NONE);
				}
				if (again || !current) {
					requestSearch();
				}
			}, Qt::QueuedConnection);
		});
	};

	requestSearch = [&] {
		if (replayingLine) {
			return;
		}
		const bool over = doorman.getGameStatus().result != GameResult::NONE;
		const SearchPurpose purpose = getViewPurpose();
		if (purpose == SearchPurpose::PLAY && engineMovePending) {
			return;	//the engine's move is about to land, the board asks again after it
		}
		if (purpose == SearchPurpose::PLAY) {
			if (over || window.getPlayGameState() != PlayView::GameState::RUNNING
				|| board.getPosition().side_to_move == window.getPlayUserColor()) {
				return;
			}
			doorman.setBoardInteractive(false);	//right away, also while an earlier search still has to finish
		} else if (over) {
			return;
		}
		if (engineThinking) {
			searchAgain = true;
			if (runningVersion != positionVersion || runningPurpose != purpose) {
				searcher.setStopSearchFlag();	//it answers an old question: cut it short, its answer gets dropped anyway
			}
			return;
		}
		startSearch(purpose);
	};

	//analysis: the best move so far as an arrow and its score, twice a second while searching
	QTimer liveTimer;
	std::uint64_t liveGeneration = 0;
	liveTimer.setInterval(500);
	QObject::connect(&liveTimer, &QTimer::timeout, &doorman, [&] {
		if (!engineThinking || runningPurpose != SearchPurpose::ANALYSIS || window.getViewMode() != ViewMode::ANALYSIS) {
			return;
		}
		if (const std::shared_ptr<const SearchSnapshot> snapshot = searchRecorder.takeSnapshot(liveGeneration)) {
			liveGeneration = snapshot->generation;
			if (snapshot->tag == positionVersion && !snapshot->finished && snapshot->bestMoveSoFar != 0) {
				showEngineArrow(snapshot->bestMoveSoFar);
				showSearchScore(doorman, snapshot->bestScoreSoFar, snapshot->root.getPosition().side_to_move);
				scoreVersion = positionVersion;
				reachedDepth = std::max(reachedDepth, snapshot->depth - 1);	//the running iteration isn't done yet
				if (snapshot->depth > settledDepth) {	//deeper than the line shown: the tint follows it while it deepens
					lineSnapshot = snapshot;
					lineOffset = 0;
					lineNode = doorman.getCurrentTreeNode();
					showControlValues();
				}
			}
		}
		searchRecorder.requestSnapshot();	//picked up at the next tick
	});
	liveTimer.start();

	//play view: the engine's side is to move (the search limit is read from the window when the search starts)
	QObject::connect(&doorman, &Doorman::engineMoveRequested, &doorman, [&](const Position&) {
		requestSearch();
	});

	//analysis: the board control slider moved
	QObject::connect(&window, &MainWindow::controlDepthChanged, &doorman, [&](int) {
		updateControlTint();
		showControlValues();
	});
	updateControlTint();

	//analysis: arrows drawn or deleted change which moves are searched
	QObject::connect(&doorman, &Doorman::userAnnotationsChanged, &doorman, [&](const std::vector<Highlight>&, const std::vector<Arrow>&) {
		updateInsights();
		if (window.getViewMode() != ViewMode::ANALYSIS || getCandidates() == searchedCandidates) {
			return;
		}
		++positionVersion;	//the running search answers another question now
		requestSearch();
	});

	QObject::connect(&window, &MainWindow::engineArrowShownChanged, &doorman, [&](bool) {
		updateInsights();
	});

	//the card only knows enabled principles
	QObject::connect(&doorman, &Doorman::principleEnabledChanged, &doorman, [&](const std::string&, bool) {
		updateInsights();
	});

	QObject::connect(&window, &MainWindow::analysisSearchLimitChanged, &doorman, [&](const EngineSearchLimit&) {
		++positionVersion;
		requestSearch();
	});
	//play view: a new limit or capture depth while the engine thinks: it starts over with them
	QObject::connect(&window, &MainWindow::playSearchSettingsChanged, &doorman, [&] {
		if (engineThinking && runningPurpose == SearchPurpose::PLAY) {
			++positionVersion;	//the running search answers the old question now: stopped, dropped, asked again
			requestSearch();
		}
	});

	//"Move now" in either view: the running search stops and its best move so far counts as its answer
	//(play view: the engine plays it, analysis: arrow and score; nothing is asked again for the same position)
	QObject::connect(&window, &MainWindow::moveNowRequested, &doorman, [&] {
		if (engineThinking && runningVersion == positionVersion && runningPurpose == getViewPurpose()) {
			searchAgain = false;
			searcher.setStopSearchFlag();
		}
	});

	QObject::connect(&window, &MainWindow::analysisQuiescenceDepthChanged, &doorman, [&](int) {
		++positionVersion;
		requestSearch();
	});

	//the view changed: the analysis searches every position, the play view only when it is the engine's turn
	//back in the play view, the running game comes back on the board if the analysis went elsewhere
	QObject::connect(&window, &MainWindow::viewModeChanged, &doorman, [&](ViewMode mode) {
		doorman.clearEngineAnnotations();
		engineArrowMove = 0;
		updateScores();
		updateInsights();
		updatePremoveSide();
		updateControlTint();
		showControlValues();
		if (mode == ViewMode::ANALYSIS) {
			doorman.setBoardInteractive(doorman.getGameStatus().result == GameResult::NONE);	//a play search may still run
		} else if (window.getPlayGameState() == PlayView::GameState::RUNNING
			&& (!treeHoldsPlayGame || doorman.getMovesToTreeNode(doorman.getCurrentTreeNode()) != playGameMoves)) {
			if (!treeHoldsPlayGame) {
				rootPosition = startingPosition;
			}
			showGame(playGameMoves, !treeHoldsPlayGame);	//asks the engine itself if it is its turn
			treeHoldsPlayGame = true;
			doorman.setBoardInteractive(board.getPosition().side_to_move == window.getPlayUserColor()
				&& doorman.getGameStatus().result == GameResult::NONE);
			return;
		} else if (window.getPlayGameState() != PlayView::GameState::RUNNING) {
			doorman.setBoardInteractive(false);	//no game to play on until the setup card starts one
			return;
		}
		requestSearch();
	});

	//play view: a new game from the starting position, the board turned to the user's side
	QObject::connect(&window, &MainWindow::newGameRequested, &doorman, [&](Color userColor) {
		playGameMoves.clear();
		treeHoldsPlayGame = true;
		window.setCurrentGame({});
		doorman.setBoardOrientation(userColor);
		insightSide = userColor;
		doorman.setPremoveSide(std::nullopt);	//drops a premove of the old game
		rootPosition = startingPosition;
		showGame({}, true);	//asks the engine right away when it plays white
		doorman.setBoardInteractive(userColor == WHITE);
		updatePremoveSide();
	});

	//from the game list: the game goes into the analysis, at its last position
	QObject::connect(&window, &MainWindow::gameChosen, &doorman, [&](const QString& path) {
		const PgnReader::Game game = window.getGameLibrary().loadGame(path);
		if (!game.ok()) {
			std::cerr << "Could not load " << path.toStdString() << ": " << game.error << std::endl;
			return;
		}
		replayingLine = true;	//no search for the view change, one for the loaded position below
		window.setViewMode(ViewMode::ANALYSIS);
		replayingLine = false;
		treeHoldsPlayGame = false;
		rootPosition = startingPosition;
		showGame(game.moves, true);
		window.setCurrentGame(path);
		doorman.setBoardInteractive(doorman.getGameStatus().result == GameResult::NONE);
	});

	//toolbar: a position from a FEN goes into the analysis, as the root of a fresh tree
	QObject::connect(&window, &MainWindow::positionSetupRequested, &doorman, [&](const Position& position) {
		replayingLine = true;	//no search for the view change, one for the new position below
		window.setViewMode(ViewMode::ANALYSIS);
		replayingLine = false;
		treeHoldsPlayGame = false;
		rootPosition = position;
		doorman.clearUserAnnotations();	//drawn for the old position
		showGame({}, true);
		window.setCurrentGame({});
	});

	//analysis: the moves up to the shown position become a new saved game
	QObject::connect(&window, &MainWindow::gameSaveRequested, &doorman, [&] {
		const std::vector<Move> moves = doorman.getMovesToTreeNode(doorman.getCurrentTreeNode());
		if (moves.empty()) {
			return;
		}
		QString error;
		const QString path = window.getGameLibrary().saveGame(moves, doorman.getGameStatus(), "?", "?", error);
		if (path.isEmpty()) {
			std::cerr << error.toStdString() << std::endl;
			return;
		}
		window.setCurrentGame(path);
	});

	//the user jumped to another move in the tree: bring the core to the same position
	QObject::connect(&doorman, &Doorman::treeNodeSelected, &doorman, [&](NodeId id, const Position&) {
		replayMoves(board, rootPosition, doorman.getMovesToTreeNode(id));
		onPositionChanged();
	});

	//a move was clicked in the search window: play the line up to it in the analysis
	QObject::connect(&window, &MainWindow::searchLineChosen, &doorman, [&](NodeId origin, const std::vector<Move>& moves) {
		replayingLine = true;
		window.setViewMode(ViewMode::ANALYSIS);
		doorman.setCurrentTreeNode(origin);
		replayMoves(board, rootPosition, doorman.getMovesToTreeNode(origin));
		onPositionChanged();
		for (Move move : moves) {
			const Position position = board.getPosition();	//copy: the generator makes and unmakes moves on board
			if (!containsMove(legalMoveGenerator.generateLegalMovesInPosition(position, board), move)) {
				break;	//the tree changed since that search
			}
			applyMove(move);
		}
		replayingLine = false;
		doorman.setBoardInteractive(doorman.getGameStatus().result == GameResult::NONE);
		requestSearch();
	});

	window.show();
	updateScores();
	updateInsights();
	requestSearch();	//the analysis of the starting position
	//first start, or the marker file next to the saved games is gone or was changed
	if (!TutorialOverlay::isMarkerCurrent()) {
		QTimer::singleShot(400, &window, &MainWindow::startTutorial);	//once the window has settled
	}
	const int exitCode = QApplication::exec();
	if (searchThread.joinable()) {
		searcher.setStopSearchFlag();	//closing mid-search: it ends at its next node
		searchThread.join();
	}
	return exitCode;
}
