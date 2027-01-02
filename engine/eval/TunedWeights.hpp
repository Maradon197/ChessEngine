#ifndef INCLUDED__CHESS_ENGINE__TUNED_WEIGHTS_HPP
#define INCLUDED__CHESS_ENGINE__TUNED_WEIGHTS_HPP

#include <array>

#include "DataTypes.hpp"
#include "EngineTypes.hpp"
struct TunedWeight {
	float middlegame = 0.0f;
	float endgame = 0.0f;
};
struct TunedComponent {
	ComponentId id = ComponentId::COUNT;
	std::array<TunedWeight, MAX_RAW_VALUES> weights{};
};

//What the pairs are made of, see PairTerms.hpp
enum class PairInputId {
	KING_HARASSERS,
	KING_CENTRALITY,
	PAWNS_IN_FRONT_OF_KING,
	KING_CAN_CASTLE,
	KING_ATTACKERS,
	ATTACKER_DISTANCE,
	PAWN_STORM_STRENGTH,
	SAFE_CHECKS,
	PASSED_PAWN_ADVANCEMENT,
	ROOK_MOBILITY,
	BLOCKADE_SQUARES,
	QUEEN_ON_BOARD,
	FILES_AT_KING,
	MINOR_MOBILITY,
	ALL_THREATS,
};

//two of them working together
enum class PairType { SAME_SIDE, VERSUS };
struct TunedPair {
	PairType type = PairType::SAME_SIDE;
	PairInputId a{};
	PairInputId b{};
	TunedWeight weight;
};

constexpr float TUNED_TEMPO = 36.01f;	//inertia advantage of the side to move

constexpr std::array<TunedWeight, 5> TUNED_MATERIAL = { {
	{ 49.93f, 109.73f },		//pawn
	{ 371.92f, 274.24f },	//knight
	{ 358.72f, 312.36f },	//bishop
	{ 470.18f, 551.98f },	//rook
	{ 1085.4f, 920.4f },		//queen
} };

//From Texel tuning on 630,000 positions rated by Stockfish 16, together with TUNED_PAIRS (util/eval_lab).
constexpr auto TUNED_COMPONENTS = std::to_array<TunedComponent>({
	{ ComponentId::KING_HARASSERS, { { { 10.01f, -7.02f }, { -1.03f, 2.87f }, { 9.84f, -9.75f }, { 1.1f, -17.87f } } } },
	{ ComponentId::KING_CENTRALITY, { { { 5.96f, 2.92f }, { 3.9f, 4.1f } } } },
	{ ComponentId::PAWNS_IN_FRONT_OF_KING, { { { -40.01f, 30.65f }, { -22.12f, 23.94f } } } },
	{ ComponentId::OPEN_FILES_AT_KING, { { { -34.44f, -18.18f }, { 7.47f, -25.36f } } } },
	{ ComponentId::SEMI_OPEN_FILES_AT_KING, { { { -14.26f, -1.21f }, { -7.97f, 0.82f } } } },
	{ ComponentId::KING_LUFT, { { { -0.76f, 6.18f } } } },
	{ ComponentId::KING_CAN_CASTLE, { { { 36.61f, -74.5f }, { 9.95f, -13.9f }, { 13.28f, 22.11f }, { 6.27f, 12.81f } } } },
	{ ComponentId::KING_ATTACKERS, { { { 3.34f, -5.18f }, { -18.18f, -2.22f } } } },
	{ ComponentId::KING_DEFENDERS, { { { 13.76f, 0.02f } } } },
	{ ComponentId::ATTACKER_DISTANCE, { { { -138.63f, 41.1f }, { -55.75f, 26.13f }, { -34.59f, 19.35f }, { -14.99f, 10.2f } } } },
	{ ComponentId::ATTACKER_COORDINATION, { { { 11.64f, 8.52f }, { 27.21f, 16.35f } } } },
	{ ComponentId::PAWN_STORM_STRENGTH, { { { 1.13f, 4.18f }, { 2.48f, 12.8f }, { 44.13f, 4.53f }, { -6.37f, 21.68f } } } },
	{ ComponentId::KING_PAWN_PROXIMITY, { { { 21.27f, 8.36f }, { 10.99f, 3.59f }, { 12.02f, -0.88f }, { 25.62f, 58.4f }, { -38.34f, 21.12f }, { -25.96f, 12.1f } } } },
	{ ComponentId::KING_KEY_SQUARES_OCCUPANCY, { { { 81.37f, 55.98f } } } },
	{ ComponentId::KNIGHTS_DEVELOPED, { { { -10.63f, -33.15f } } } },
	{ ComponentId::BISHOPS_DEVELOPED, { { { -4.65f, -4.43f } } } },
	{ ComponentId::CENTRAL_ROOKS, { { { 16.39f, -16.92f } } } },
	{ ComponentId::QUEEN_EXPOSURE, { { { -10.75f, 34.2f }, { -5.27f, -11.5f } } } },
	{ ComponentId::THREATS_MVV_LVA, { { { -7.72f, 43.34f }, { 15.69f, 50.08f }, { 25.1f, 48.08f }, { 28.15f, 24.55f }, { 40.37f, 14.97f }, { 36.54f, 42.32f }, { 41.07f, 54.6f } } } },
	{ ComponentId::PAWN_HARASSMENT, { { { 48.89f, 39.84f }, { 57.31f, 46.46f }, { 63.32f, 20.75f }, { 60.08f, -8.97f } } } },
	{ ComponentId::SAFE_CHECKS, { { { 108.96f, 15.99f }, { 40.63f, 33.71f }, { 82.18f, 6.13f }, { 47.42f, 28.7f } } } },
	{ ComponentId::CENTER_CONTROL, { { { 6.3f, -11.73f }, { 5.49f, -3.64f }, { 7.25f, 2.1f }, { 0.76f, 2.35f }, { 5.09f, 7.92f } } } },
	{ ComponentId::BASE_CONTROL, { { { 3.71f, 4.29f } } } },
	{ ComponentId::PAWN_CHAINS, { { { -0.09f, 2.93f } } } },
	{ ComponentId::DOUBLED_PAWNS, { { { 7.14f, -27.03f } } } },
	{ ComponentId::ISOLATED_PAWNS, { { { -10.39f, -3.36f } } } },
	{ ComponentId::BACKWARDS_PAWNS, { { { -13.56f, -3.95f } } } },
	{ ComponentId::PAWN_ISLANDS, { { { -14.28f, 3.68f } } } },
	{ ComponentId::PASSED_PAWNS, { { { -0.69f, 43.49f }, { 2.4f, 9.07f } } } },
	{ ComponentId::C_AND_D_PAWNS, { { { 34.89f, 5.63f } } } },
	{ ComponentId::PRESSURE_ON_WEAKNESS, { { { -4.69f, 15.51f }, { -3.56f, 11.69f }, { 2.97f, 19.57f }, { 1.79f, 1.64f } } } },
	{ ComponentId::OUTPOST_SQUARES, { { { 3.38f, 1.24f }, { 3.95f, 4.45f }, { 6.57f, 4.28f } } } },
	{ ComponentId::PAWN_BREAKS, { { { 2.47f, 6.62f } } } },
	{ ComponentId::PAWN_LEVERS, { { { -3.56f, 4.08f } } } },
	{ ComponentId::PASS_CANDIDATES, { { { 7.14f, 12.36f } } } },
	{ ComponentId::PASSED_PAWN_ADVANCEMENT, { { { 4.22f, -34.18f }, { 6.26f, -30.62f }, { -3.92f, 13.55f }, { -0.69f, 58.44f }, { -18.64f, 168.43f }, { -21.26f, 256.9f } } } },
	{ ComponentId::PASSED_PAWN_PATH, { { { -10.43f, 10.39f }, { 3.64f, -19.62f } } } },
	{ ComponentId::ROOKS_BEHIND_PASSED_PAWNS, { { { 11.15f, 16.56f }, { 8.49f, 51.86f } } } },
	{ ComponentId::PASSED_PAWNS_ON_BAD_BISHOP_COLOR, { { { 7.91f, -3.08f } } } },
	{ ComponentId::KNIGHTS_ON_OUTPOSTS, { { { 32.3f, 21.7f } } } },
	{ ComponentId::KNIGHT_MOBILITY, { { { 7.48f, 0.22f }, { 17.48f, 12.56f }, { 0.53f, 1.76f } } } },
	{ ComponentId::FIANCHETTOED_BISHOPS, { { { 14.36f, -11.19f } } } },
	{ ComponentId::GOOD_BAD_BISHOP, { { { 2.52f, -8.88f }, { 9.28f, -3.16f } } } },
	{ ComponentId::BISHOP_PAIR, { { { 57.6f, 41.76f } } } },
	{ ComponentId::BISHOP_MOBILITY, { { { -3.57f, 21.28f }, { 11.93f, 12.19f }, { 5.77f, -4.29f } } } },
	{ ComponentId::CONNECTED_ROOKS, { { { 8.03f, 13.14f } } } },
	{ ComponentId::ROOK_ON_OPEN_FILE, { { { 30.68f, 14.45f } } } },
	{ ComponentId::ROOK_ON_SEMI_OPEN_FILE, { { { 13.92f, 5.9f } } } },
	{ ComponentId::ROOK_ON_SEVENTH, { { { 13.65f, 18.21f } } } },
	{ ComponentId::LIFTED_ROOK, { { { 6.12f, -4.51f } } } },
	{ ComponentId::ROOK_MOBILITY, { { { 8.23f, 9.47f }, { 1.3f, 2.64f }, { 2.9f, -1.54f } } } },
	{ ComponentId::BLOCKADE_SQUARES, { { { 35.11f, 25.41f }, { 31.66f, 23.33f }, { 16.14f, -12.29f }, { 19.56f, -27.4f }, { 81.86f, -11.52f } } } },
	{ ComponentId::PINS, { { { 9.69f, 21.01f }, { 25.04f, 17.37f }, { 15.4f, 17.89f } } } },
	{ ComponentId::X_RAY_ATTACKS, { { { 19.22f, -0.08f }, { 57.34f, 117.0f } } } },
	{ ComponentId::LONG_DIAGONALS, { { { -2.9f, 4.77f }, { -8.2f, 11.36f } } } },
	{ ComponentId::BATTERIES, { { { 22.82f, 31.84f }, { 5.61f, 18.46f } } } },
});

//What two values are worth together, on top of their own weights above. Strongest first
constexpr auto TUNED_PAIRS = std::to_array<TunedPair>({
	{ PairType::SAME_SIDE, PairInputId::KING_ATTACKERS, PairInputId::SAFE_CHECKS, { 14.58f, -5.78f } },
	{ PairType::SAME_SIDE, PairInputId::PAWNS_IN_FRONT_OF_KING, PairInputId::KING_CENTRALITY, { 4.325f, -4.071f } },
	{ PairType::VERSUS, PairInputId::ATTACKER_DISTANCE, PairInputId::FILES_AT_KING, { 4.757f, -3.166f } },
	{ PairType::VERSUS, PairInputId::SAFE_CHECKS, PairInputId::ALL_THREATS, { 21.263f, 13.105f } },
	{ PairType::SAME_SIDE, PairInputId::SAFE_CHECKS, PairInputId::SAFE_CHECKS, { -6.145f, -7.864f } },
	{ PairType::SAME_SIDE, PairInputId::QUEEN_ON_BOARD, PairInputId::KING_CENTRALITY, { 20.979f, -4.289f } },
	{ PairType::VERSUS, PairInputId::KING_HARASSERS, PairInputId::PAWNS_IN_FRONT_OF_KING, { -4.338f, 1.969f } },
	{ PairType::SAME_SIDE, PairInputId::QUEEN_ON_BOARD, PairInputId::PAWNS_IN_FRONT_OF_KING, { -3.63f, 15.828f } },
	{ PairType::VERSUS, PairInputId::FILES_AT_KING, PairInputId::MINOR_MOBILITY, { -0.538f, 1.699f } },
	{ PairType::SAME_SIDE, PairInputId::ATTACKER_DISTANCE, PairInputId::ROOK_MOBILITY, { 0.559f, -0.681f } },
	{ PairType::VERSUS, PairInputId::PASSED_PAWN_ADVANCEMENT, PairInputId::BLOCKADE_SQUARES, { 0.135f, -13.449f } },
	{ PairType::SAME_SIDE, PairInputId::KING_CENTRALITY, PairInputId::PASSED_PAWN_ADVANCEMENT, { 3.495f, -3.543f } },
	{ PairType::SAME_SIDE, PairInputId::MINOR_MOBILITY, PairInputId::MINOR_MOBILITY, { -0.187f, -0.093f } },
	{ PairType::VERSUS, PairInputId::QUEEN_ON_BOARD, PairInputId::MINOR_MOBILITY, { -7.15f, 14.142f } },
	{ PairType::SAME_SIDE, PairInputId::KING_HARASSERS, PairInputId::QUEEN_ON_BOARD, { 18.197f, 11.533f } },
	{ PairType::SAME_SIDE, PairInputId::ALL_THREATS, PairInputId::ALL_THREATS, { 10.203f, -0.163f } },
	{ PairType::SAME_SIDE, PairInputId::KING_ATTACKERS, PairInputId::KING_ATTACKERS, { 2.135f, 1.434f } },
	{ PairType::VERSUS, PairInputId::ATTACKER_DISTANCE, PairInputId::KING_CENTRALITY, { 2.931f, 0.965f } },
	{ PairType::VERSUS, PairInputId::KING_CENTRALITY, PairInputId::MINOR_MOBILITY, { 0.67f, 0.485f } },
	{ PairType::VERSUS, PairInputId::SAFE_CHECKS, PairInputId::KING_CAN_CASTLE, { -21.685f, 52.695f } },
	{ PairType::SAME_SIDE, PairInputId::ATTACKER_DISTANCE, PairInputId::ATTACKER_DISTANCE, { 1.777f, -0.742f } },
	{ PairType::SAME_SIDE, PairInputId::PAWN_STORM_STRENGTH, PairInputId::PASSED_PAWN_ADVANCEMENT, { -1.175f, -3.453f } },
	{ PairType::SAME_SIDE, PairInputId::PASSED_PAWN_ADVANCEMENT, PairInputId::PASSED_PAWN_ADVANCEMENT, { 1.945f, 1.245f } },
	{ PairType::VERSUS, PairInputId::PAWNS_IN_FRONT_OF_KING, PairInputId::ROOK_MOBILITY, { 1.021f, -1.224f } },
	{ PairType::SAME_SIDE, PairInputId::QUEEN_ON_BOARD, PairInputId::MINOR_MOBILITY, { -8.304f, 5.207f } },
	{ PairType::VERSUS, PairInputId::FILES_AT_KING, PairInputId::PASSED_PAWN_ADVANCEMENT, { 1.579f, 1.71f } },
	{ PairType::SAME_SIDE, PairInputId::ATTACKER_DISTANCE, PairInputId::PASSED_PAWN_ADVANCEMENT, { 2.673f, -0.163f } },
	{ PairType::VERSUS, PairInputId::PAWNS_IN_FRONT_OF_KING, PairInputId::FILES_AT_KING, { 2.114f, -2.368f } },
	{ PairType::VERSUS, PairInputId::QUEEN_ON_BOARD, PairInputId::ROOK_MOBILITY, { -8.659f, 7.751f } },
	{ PairType::SAME_SIDE, PairInputId::PAWNS_IN_FRONT_OF_KING, PairInputId::ROOK_MOBILITY, { -0.842f, 1.175f } },
});

#endif //!INCLUDED__CHESS_ENGINE__TUNED_WEIGHTS_HPP
