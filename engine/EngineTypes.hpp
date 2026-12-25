#ifndef INCLUDED__CHESS_ENGINE__ENGINE_TYPES_HPP
#define INCLUDED__CHESS_ENGINE__ENGINE_TYPES_HPP

#include <array>
#include <cstdint>
#include <string_view>
#include <optional>
#include <vector>

#include "DataTypes.hpp"


enum class PrincipleDifficulty { BEGINNER, INTERMEDIATE, ADVANCED, EXPERT, COUNT };
enum class GamePart { OPENING, MIDGAME, ATTACKING_MIDGAME, ENDGAME, COUNT };
enum class PrincipleFocus { PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING, SPACE, STRATEGY, COORDINATION, COUNT };


//Set of enum values stored as bits: bit i is set iff enum value i is contained
//The enums themselves stay plain indices, so COUNT keeps working for loops / arrays
//Usage: GamePart::OPENING | GamePart::MIDGAME, flags.has(GamePart::ENDGAME)
template <typename E>
struct EnumFlags {
	static_assert(static_cast<unsigned>(E::COUNT) <= 32, "EnumFlags: enum has too many values for 32 bits");

	std::uint32_t bits = 0;

	constexpr EnumFlags() = default;
	constexpr EnumFlags(E value) : bits(1u << static_cast<unsigned>(value)) {}	//implicit on purpose: single values are valid sets

	constexpr bool has(E value) const { return (bits & EnumFlags(value).bits) != 0; }
	constexpr bool empty() const { return bits == 0; }

	constexpr EnumFlags operator|(EnumFlags other) const {
		EnumFlags result;
		result.bits = bits | other.bits;
		return result;
	}
};

using GamePartFlags = EnumFlags<GamePart>;
using PrincipleFocusFlags = EnumFlags<PrincipleFocus>;

constexpr GamePartFlags operator|(GamePart a, GamePart b) { return GamePartFlags(a) | b; }
constexpr PrincipleFocusFlags operator|(PrincipleFocus a, PrincipleFocus b) { return PrincipleFocusFlags(a) | b; }


//This struct is more important than it looks!
//The order here determines the order in:
//		namespace
//		function declarations
//		final output vector!
enum class PrincipleId {
	//Development
	DEVELOP_KNIGHTS_BEFORE_BISHOPS,
	DONT_MOVE_SAME_PIECE_TWICE,
	NO_EARLY_QUEEN_MOVES,
	CASTLE_OFTEN_EARLY,
	CENTRALIZE_ROOKS,
	UNPIN_KNIGHTS_WITH_BISHOPS,
	FIANCHETTO_SQUARES,

	//Center & Space
	CONTEST_THE_CENTER,
	KICK_OUT_PIECES,
	TAKE_PAWN_SPACE,
	C_AND_D_PAWNS_TOGETHER,

	//Pawn Structure
	STRONG_PAWN_CHAINS,
	AVOID_UNINFLUENTIAL_DOUBLED_PAWNS,
	ALLOW_INFLUENTIAL_DOUBLED_PAWNS,
	PAWN_BREAKS,
	ATTACK_BACKWARDS_PAWNS,
	BLOCK_ISOLATED_PAWNS,
	KEEP_KING_FILES_CLOSED,
	CREATE_KING_LUFT,

	//Piece Activity
	OUTPOST_SQUARES,
	KNIGHT_REROUTES,
	BISHOP_QUEEN_BATTERIES,
	CREATE_PINS,
	ROOKS_ON_OPEN_FILES,
	ROOKS_ON_SEMI_OPEN_FILES,

	//Attack & Initiative
	CREATE_THREATS,
	TEMPO_WINNING_MOVES,
	RULE_OF_PLUS_TWO,
	KEEP_ATTACKERS,
	COORDINATE_ATTACKERS,
	LOCK_DOWN_CENTER,
	OPEN_UP_CENTER,
	ROOK_LIFTS,
	F_AND_H_PAWN_STORMS,

	//Endgame & Conversion
	TRADE_WHEN_UP_MATERIAL,
	ACTIVATE_KING_WITHOUT_QUEENS,
	KING_OFF_BACK_RANK,
	CREATE_PASSED_PAWNS,
	PUSH_PASSED_PAWNS,
	ROOKS_BEHIND_PASSED_PAWNS,
	BLOCKADE_SQUARES,
	BISHOP_BLOCKADE_SQUARES,
	PUSH_BAD_BISHOP_PAWNS,

	COUNT
};

//Same for this enum
enum class ComponentId {
//KING

	//King safety
	KING_HARASSERS,
	KING_CENTRALITY,
	PAWNS_IN_FRONT_OF_KING,
	OPEN_FILES_AT_KING,
	SEMI_OPEN_FILES_AT_KING,
	KING_LUFT,
	KING_CAN_CASTLE,

	//Attack pressure
	KING_ATTACKERS,
	KING_DEFENDERS,
	ATTACKER_DISTANCE,
	ATTACKER_COORDINATION,
	PAWN_STORM_STRENGTH,

	//King as a piece
	KING_PAWN_PROXIMITY,
	KING_KEY_SQUARES_OCCUPANCY,

//DEVELOPMENT

	KNIGHTS_DEVELOPED,
	BISHOPS_DEVELOPED,
	CENTRAL_ROOKS,
	QUEEN_EXPOSURE,

//INITIATIVE

	THREATS_MVV_LVA,
	PAWN_HARASSMENT,
	SAFE_CHECKS,

//SPACE

	CENTER_CONTROL,
	LOCKED_CENTER,
	BASE_CONTROL,

//PAWNS

	//Pawn structure
	PAWN_CHAINS,
	DOUBLED_PAWNS,
	ISOLATED_PAWNS,
	BACKWARDS_PAWNS,
	PAWN_ISLANDS,
	PASSED_PAWNS,
	C_AND_D_PAWNS,
	PRESSURE_ON_WEAKNESS,
	OUTPOST_SQUARES,

	//Pawn dynamics
	PAWN_BREAKS,
	PAWN_LEVERS,
	PASS_CANDIDATES,
	PASSED_PAWN_ADVANCEMENT,
	PASSED_PAWN_PATH,
	ROOKS_BEHIND_PASSED_PAWNS,
	PASSED_PAWNS_ON_BAD_BISHOP_COLOR,

//KNIGHTS

	KNIGHTS_ON_OUTPOSTS,
	KNIGHT_MOBILITY,

//BISHOPS

	FIANCHETTOED_BISHOPS,
	GOOD_BAD_BISHOP,
	BISHOP_PAIR,
	OPPOSITE_COLOR_BISHOPS,
	BISHOP_MOBILITY,

//ROOKS

	CONNECTED_ROOKS,
	ROOK_ON_OPEN_FILE,
	ROOK_ON_SEMI_OPEN_FILE,
	ROOK_ON_SEVENTH,
	LIFTED_ROOK,
	ROOK_MOBILITY,

//GEOMETRY

	BLOCKADE_SQUARES,
	PINS,
	X_RAY_ATTACKS,
	LONG_DIAGONALS,
	BATTERIES,

//MISC

	RELATIVE_LEAD,
	QUEEN_ON_BOARD,

	COUNT
};


constexpr PrincipleDifficulty getPrincipleDifficulty(int spotElo) {
	return spotElo <= 600 ? PrincipleDifficulty::BEGINNER
		: spotElo <= 1200 ? PrincipleDifficulty::INTERMEDIATE
		: spotElo <= 1800 ? PrincipleDifficulty::ADVANCED
		: PrincipleDifficulty::EXPERT;
};


struct EvalContext {
	//TODO: hashed stuff
	const Position& pos;
};

using EvalValue = float;


//vector with one entry per value of an enum (E needs COUNT), accessed by that enum: results[ComponentId::PINS]
template <typename E, typename T>
class EnumVector {
private:
	std::vector<T> values = std::vector<T>(static_cast<std::size_t>(E::COUNT));
public:
	T& operator[](E id) { return values[static_cast<std::size_t>(id)]; }
	const T& operator[](E id) const { return values[static_cast<std::size_t>(id)]; }
};


//COMPONENTS

struct EvidenceBitboards {
	Bitboard ownSquares = 0;
	Bitboard enemySquares = 0;
	MoveList ownMoves{};
	MoveList enemyMoves{};
};

//The plain counts behind a component: no weights, no clamp, both sides separate.
//Network input. The same slot means the same thing in every position, unused slots stay 0
constexpr std::size_t MAX_RAW_VALUES = 8;
struct RawValues {
	std::size_t count = 0;	//used slots per side
	std::array<int, MAX_RAW_VALUES> own{};
	std::array<int, MAX_RAW_VALUES> enemy{};
};

using ComponentEvalFunction = float (*)(const EvalContext&);
using ComponentEvidenceFunction = EvidenceBitboards (*)(const EvalContext&);
using ComponentRawFunction = RawValues (*)(const EvalContext&);

struct ComponentResult {
	float score = 0.0f;
	std::optional<EvidenceBitboards> evidence;	//empty if only the scores were calculated
};

using ComponentResults = EnumVector<ComponentId, ComponentResult>;

struct ComponentInfo {
	ComponentId id = ComponentId::COUNT;

	ComponentEvalFunction calculateScore = nullptr;
	ComponentEvidenceFunction gatherEvidence = nullptr;
	ComponentRawFunction gatherRawValues = nullptr;

	Bitboard scope = 0;	//idea: if nothing inside the scope changed (~ pos.totalOccupancy & scope), dont re-calc!

	bool isSigned = true;	//false: describes the position, same value for both sides -> must not be part of a principle's sum
};


//PRINCIPLES

struct ComponentWeight {
	ComponentId id = ComponentId::COUNT;
	float weight = 0.0f;
};

struct PrincipleEvidence {
	ComponentId component = ComponentId::COUNT;	//who found it, e.g. for one color per component
	EvidenceBitboards bitboards;
};

struct PrincipleResult {
	float score = 0.0f;	//[-100, 100] in the perspective of the side to move
	std::vector<PrincipleEvidence> evidence;	//one entry per component, empty if only the scores were calculated
};

using PrincipleResults = EnumVector<PrincipleId, PrincipleResult>;
using PrincipleEvalFunction = PrincipleResult (*)(const ComponentResults&);

//TODO: use std::optional for this
struct PrincipleInfo {
	PrincipleId id = PrincipleId::COUNT;	//primary key
	std::string_view title;
	std::string_view imagePath;
	int spotElo = 0;
	std::string_view description;
	std::string_view explanation;	//optional
	GamePartFlags gamePart;			//empty = unset
	PrincipleFocusFlags focus;		//empty = unset
	PrincipleEvalFunction evaluate = nullptr;
};

#endif //!INCLUDED__CHESS_ENGINE__ENGINE_TYPES_HPP
