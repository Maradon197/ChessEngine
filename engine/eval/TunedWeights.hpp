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

constexpr float TUNED_TEMPO = 53.7f;	//inertia advantage of the side to move

constexpr std::array<TunedWeight, 5> TUNED_MATERIAL = { {
	{ 24.5f, 91.6f },		//pawn
	{ 292.56f, 272.37f },	//knight
	{ 213.2f, 321.82f },	//bishop
	{ 373.36f, 542.21f },	//rook
	{ 946.3f, 925.4f },		//queen
} };

//From Texel tuning on stockfish position test set
constexpr auto TUNED_COMPONENTS = std::to_array<TunedComponent>({
	{ ComponentId::KING_HARASSERS, { { { -13.86f, 1.52f }, { -27.28f, 7.47f }, { 1.68f, -22.37f }, { -8.45f, 7.55f } } } },
	{ ComponentId::KING_CENTRALITY, { { { 30.02f, -7.06f }, { 60.98f, -11.24f } } } },
	{ ComponentId::PAWNS_IN_FRONT_OF_KING, { { { 14.49f, -10.98f }, { -19.31f, 11.06f } } } },
	{ ComponentId::OPEN_FILES_AT_KING, { { { -86.53f, 27.06f }, { -27.92f, 7.55f } } } },
	{ ComponentId::SEMI_OPEN_FILES_AT_KING, { { { -33.37f, 20.68f }, { -29.99f, 33.55f } } } },
	{ ComponentId::KING_LUFT, { { { -7.13f, 2.78f } } } },
	{ ComponentId::KING_CAN_CASTLE, { { { 23.11f, -25.81f }, { 5.33f, 38.16f }, { 6.82f, 5.41f }, { 9.51f, -6.19f } } } },
	{ ComponentId::KING_ATTACKERS, { { { 32.65f, -4.93f }, { -21.54f, -5.46f } } } },
	{ ComponentId::KING_DEFENDERS, { { { 24.5f, -6.66f } } } },
	{ ComponentId::ATTACKER_DISTANCE, { { { -54.33f, -19.3f }, { 25.47f, -10.69f }, { 11.82f, -1.76f }, { 9.6f, -3.2f } } } },
	{ ComponentId::ATTACKER_COORDINATION, { { { 45.36f, -4.76f }, { 32.94f, 3.09f } } } },
	{ ComponentId::PAWN_STORM_STRENGTH, { { { -14.54f, 14.7f }, { 1.61f, 2.68f }, { -3.37f, 0.16f }, { 0.62f, -75.19f } } } },
	{ ComponentId::KING_PAWN_PROXIMITY, { { { -15.9f, 34.37f }, { 6.95f, 14.64f }, { 1.49f, 10.87f }, { 6.48f, 46.8f }, { -17.96f, 18.91f }, { -14.45f, 7.83f } } } },
	{ ComponentId::KING_KEY_SQUARES_OCCUPANCY, { { { -31.81f, 50.04f } } } },
	{ ComponentId::KNIGHTS_DEVELOPED, { { { -9.06f, -25.44f } } } },
	{ ComponentId::BISHOPS_DEVELOPED, { { { -12.05f, -6.52f } } } },
	{ ComponentId::CENTRAL_ROOKS, { { { 15.75f, -11.82f } } } },
	{ ComponentId::QUEEN_EXPOSURE, { { { 2.0f, 33.66f }, { -8.39f, -44.01f } } } },
	{ ComponentId::THREATS_MVV_LVA, { { { 17.55f, 46.8f }, { 44.41f, 56.8f }, { 63.65f, 67.25f }, { 83.75f, 32.86f }, { 74.47f, -49.05f }, { 68.85f, 83.39f }, { 80.91f, 217.62f } } } },
	{ ComponentId::PAWN_HARASSMENT, { { { 90.36f, 60.6f }, { 101.47f, 77.7f }, { 72.99f, 93.05f }, { 94.58f, 96.08f } } } },
	{ ComponentId::SAFE_CHECKS, { { { 84.92f, -12.23f }, { 35.31f, 8.82f }, { 93.32f, -20.03f }, { 60.33f, -16.53f } } } },
	{ ComponentId::CENTER_CONTROL, { { { 11.25f, -16.04f }, { 8.18f, 1.86f }, { 9.12f, 1.56f }, { 0.8f, 5.34f }, { 8.75f, 15.27f } } } },
	{ ComponentId::BASE_CONTROL, { { { 1.35f, 10.43f } } } },
	{ ComponentId::PAWN_CHAINS, { { { 3.49f, -10.54f } } } },
	{ ComponentId::DOUBLED_PAWNS, { { { 29.58f, -27.64f } } } },
	{ ComponentId::ISOLATED_PAWNS, { { { -20.75f, -3.87f } } } },
	{ ComponentId::BACKWARDS_PAWNS, { { { -18.5f, -0.2f } } } },
	{ ComponentId::PAWN_ISLANDS, { { { -11.71f, 26.81f } } } },
	{ ComponentId::PASSED_PAWNS, { { { -0.24f, 33.24f }, { 5.86f, -1.07f } } } },
	{ ComponentId::C_AND_D_PAWNS, { { { 41.77f, -0.81f } } } },
	{ ComponentId::PRESSURE_ON_WEAKNESS, { { { -10.15f, 20.86f }, { -13.11f, 16.23f }, { -16.75f, 24.07f }, { 0.56f, 2.65f } } } },
	{ ComponentId::OUTPOST_SQUARES, { { { -3.23f, 6.28f }, { 4.12f, 8.78f }, { 5.21f, 5.3f } } } },
	{ ComponentId::PAWN_BREAKS, { { { 3.55f, 14.44f } } } },
	{ ComponentId::PAWN_LEVERS, { { { 16.49f, 1.23f } } } },
	{ ComponentId::PASS_CANDIDATES, { { { 10.49f, 7.32f } } } },
	{ ComponentId::PASSED_PAWN_ADVANCEMENT, { { { 5.94f, -16.96f }, { 6.64f, -22.06f }, { -13.56f, 10.17f }, { 3.67f, 49.85f }, { -9.43f, 154.01f }, { 28.58f, 246.15f } } } },
	{ ComponentId::PASSED_PAWN_PATH, { { { -10.06f, 6.14f }, { 21.6f, -38.1f } } } },
	{ ComponentId::ROOKS_BEHIND_PASSED_PAWNS, { { { 15.14f, 8.72f }, { 13.94f, 50.59f } } } },
	{ ComponentId::PASSED_PAWNS_ON_BAD_BISHOP_COLOR, { { { 19.59f, -11.67f } } } },
	{ ComponentId::KNIGHTS_ON_OUTPOSTS, { { { 53.67f, 14.91f } } } },
	{ ComponentId::KNIGHT_MOBILITY, { { { 0.0f, 0.0f }, { 13.79f, 2.89f }, { -0.39f, 0.96f } } } },
	{ ComponentId::FIANCHETTOED_BISHOPS, { { { 20.36f, -25.5f } } } },
	{ ComponentId::GOOD_BAD_BISHOP, { { { 11.68f, -4.33f }, { 14.23f, 1.05f } } } },
	{ ComponentId::BISHOP_PAIR, { { { 97.18f, 44.46f } } } },
	{ ComponentId::BISHOP_MOBILITY, { { { 0.0f, 0.0f }, { 5.92f, 0.56f }, { 8.95f, -0.15f } } } },
	{ ComponentId::CONNECTED_ROOKS, { { { 36.35f, 0.71f } } } },
	{ ComponentId::ROOK_ON_OPEN_FILE, { { { 75.37f, -6.6f } } } },
	{ ComponentId::ROOK_ON_SEMI_OPEN_FILE, { { { 33.91f, -8.87f } } } },
	{ ComponentId::ROOK_ON_SEVENTH, { { { -23.26f, 38.47f } } } },
	{ ComponentId::LIFTED_ROOK, { { { 3.11f, -0.96f } } } },
	{ ComponentId::ROOK_MOBILITY, { { { 0.0f, 0.0f }, { 5.71f, -0.58f }, { 5.79f, 2.01f } } } },
	{ ComponentId::BLOCKADE_SQUARES, { { { 9.41f, 53.26f }, { 38.38f, 36.56f }, { -17.4f, 82.12f }, { -21.77f, 38.23f }, { 29.23f, 56.18f } } } },
	{ ComponentId::PINS, { { { 23.92f, 36.56f }, { 41.46f, 25.73f }, { 24.67f, 34.98f } } } },
	{ ComponentId::X_RAY_ATTACKS, { { { 17.45f, -1.96f }, { 73.66f, 82.0f } } } },
	{ ComponentId::LONG_DIAGONALS, { { { -7.41f, 9.71f }, { -7.18f, 7.44f } } } },
	{ ComponentId::BATTERIES, { { { 48.94f, 24.55f }, { 15.14f, 25.18f } } } },
});

#endif //!INCLUDED__CHESS_ENGINE__TUNED_WEIGHTS_HPP
