#ifndef GUITYPES_HPP
#define GUITYPES_HPP

#include <array>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>

#include "DataTypes.hpp"
#include "MoveBits.hpp"
#include "EngineTypes.hpp"

using NodeId = std::uint32_t;
constexpr NodeId ROOT_NODE = 0;	//starting position, always exists

enum class EvalCriterion {WEIGHTED_MATERIAL, KING_SAFETY, PIECE_ACTIVITY, SPACE, COUNT};

constexpr int CRITERION_MIN = -3;
constexpr int CRITERION_MAX = 3;

//one value per square, indexed by Square (a1 = 0); positive is good for white, negative for black
using SquareValues = std::array<float, 64>;

enum class ThemeMode {SYSTEM, LIGHT, DARK};

enum class ColorRole {
	LIGHT_SQUARE, DARK_SQUARE, LAST_MOVE, SELECTION, LEGAL_MOVE,
	USER_HIGHLIGHT, USER_ARROW, ENGINE_HIGHLIGHT, ENGINE_ARROW,
	EVAL_PANEL, MOVES_PANEL, PRINCIPLES_PANEL,
	COUNT
};
constexpr std::size_t COLOR_ROLE_COUNT = static_cast<std::size_t>(ColorRole::COUNT);

using ColorValue = std::uint32_t;

inline constexpr const char* SETTINGS_ORGANIZATION = "ChessEngineGUI";
inline constexpr const char* SETTINGS_APPLICATION = "ChessEngineGUI";

enum class KeyAction {
	TOGGLE_SIDEBAR, MOVE_TREE, PRINCIPLE_DRAWER, CLOSE_DRAWER, TREE_BACK, TREE_FORWARD,
	SWITCH_MODE, FOCUS_MODE, SEARCH_WINDOW, GAME_LIST,
	COUNT
};
constexpr std::size_t KEY_ACTION_COUNT = static_cast<std::size_t>(KeyAction::COUNT);

enum class KeyMode {TOGGLE, HOLD};

//the two pages of the main window: everything for analysing, or just the board for playing the engine
enum class ViewMode {ANALYSIS, PLAY};

//how far the engine looks ahead in the play view, in plies (half-moves); chosen on the slider there
constexpr int MIN_SEARCH_DEPTH = 1;
constexpr int MAX_SEARCH_DEPTH = 10;	//no iterative deepening and no stopping yet: the top end is slow
constexpr int DEFAULT_SEARCH_DEPTH = 5;
constexpr int DEFAULT_ANALYSIS_DEPTH = 4;
//plies of captures behind the horizon (quiescence search), 0 = off
constexpr int MIN_QUIESCENCE_DEPTH = 0;
constexpr int MAX_QUIESCENCE_DEPTH = 12;
constexpr int DEFAULT_QUIESCENCE_DEPTH = 6;	//same as SearchLimits::DEFAULT_QUIESCENCE_DEPTH

//own types so they can't be mixed up with Square and Move
class Highlight {
public:
	constexpr Highlight() = default;
	constexpr explicit Highlight(Square square) : square(square) {}

	constexpr Square toSquare() const { return square; }

	constexpr bool operator==(const Highlight& other) const = default;

private:
	Square square = NO_SQUARE;
};

//keeps only source and destination
class Arrow {
public:
	constexpr Arrow() = default;
	constexpr explicit Arrow(Move move) : move(moveBits::getFromTo(move)) {}
	constexpr Arrow(Square source, Square destination) : move(moveBits::makeMove(source, destination)) {}

	constexpr Move toMove() const { return move; }
	constexpr Square getSource() const { return moveBits::getSource(move); }
	constexpr Square getDestination() const { return moveBits::getDestination(move); }

	constexpr bool operator==(const Arrow& other) const = default;

private:
	Move move = 0;
};

//GUI copy of one PRINCIPLES entry with added runtime state
struct Principle {
	PrincipleId id = PrincipleId::COUNT;
	std::string title;
	std::string imagePath;
	int spotElo = 0;
	std::string description;
	std::string explanation;
	GamePartFlags gamePart;
	PrincipleFocusFlags focus;
	bool enabled = true;   //chosen by the user
	bool useful = false;   //decided by the engine
};

//a faint piece drawn where a piece will stand a few half-moves later (engine annotation)
struct GhostPiece {
	Square square = NO_SQUARE;
	Color color = WHITE;
	PieceType type = PAWN;

	bool operator==(const GhostPiece& other) const = default;
};

//one principle that speaks for or against a move, see MoveExplanationWidget
struct PrincipleReason {
	PrincipleId id = PrincipleId::COUNT;
	std::string title;
	std::string description;
	float strength = 0;	//how unusual the move is for this principle compared to the other legal moves: 1 noticeable, 3+ very clear
	int delayPlies = 0;	//0: the move itself does it, n: only n half-moves later, in the exchange that follows

	bool operator==(const PrincipleReason& other) const = default;
};

//why the engine likes (or doesn't like) one move, told with the principles the user has enabled
struct MoveExplanation {
	Move move = 0;
	std::string label;	//SAN
	bool winsMaterial = false;	//not a principle: the weighted material evaluation's job, shown as its own category
	std::vector<PrincipleReason> reasons;	//up to 3, strongest first
	std::vector<PrincipleReason> objections;	//up to 2, strongest first
	bool allPrinciplesEnabled = true;	//picks the hint when nothing explains the move

	bool operator==(const MoveExplanation& other) const = default;
};

//one principle row of the "why this move" card, picked by a click
struct ExplanationPick {
	Move move = 0;	//the explained move, 0: nothing picked
	PrincipleId id = PrincipleId::COUNT;
	bool objection = false;

	bool operator==(const ExplanationPick& other) const = default;
};

#endif
