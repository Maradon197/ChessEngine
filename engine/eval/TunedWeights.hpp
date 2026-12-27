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

constexpr float TUNED_TEMPO = 33.76f;	//inertia advantage of the side to move

constexpr std::array<TunedWeight, 5> TUNED_MATERIAL = { {
	{ 51.8f, 112.58f },		//pawn
	{ 364.57f, 274.13f },	//knight
	{ 362.12f, 290.95f },	//bishop
	{ 461.98f, 542.58f },	//rook
	{ 1088.15f, 945.15f },		//queen
} };

//From Texel tuning on 1.3 million positions rated by Stockfish 16
constexpr auto TUNED_COMPONENTS = std::to_array<TunedComponent>({
	{ ComponentId::KING_HARASSERS, { { { -3.88f, -2.07f }, { -9.5f, 6.38f }, { 2.01f, -12.73f }, { -7.66f, 12.02f } } } },
	{ ComponentId::KING_CENTRALITY, { { { 22.31f, -7.68f }, { 12.78f, -3.08f } } } },
	{ ComponentId::PAWNS_IN_FRONT_OF_KING, { { { 11.04f, -7.23f }, { -0.57f, -1.0f } } } },
	{ ComponentId::OPEN_FILES_AT_KING, { { { -40.2f, 5.16f }, { -11.34f, -1.04f } } } },
	{ ComponentId::SEMI_OPEN_FILES_AT_KING, { { { -26.38f, 12.19f }, { -25.37f, 16.65f } } } },
	{ ComponentId::KING_LUFT, { { { 4.71f, 0.89f } } } },
	{ ComponentId::KING_CAN_CASTLE, { { { 15.44f, -23.63f }, { 2.39f, 6.47f }, { 12.63f, -1.35f }, { 5.25f, 6.97f } } } },
	{ ComponentId::KING_ATTACKERS, { { { 18.17f, -0.19f }, { -11.43f, -5.97f } } } },
	{ ComponentId::KING_DEFENDERS, { { { 10.9f, -0.85f } } } },
	{ ComponentId::ATTACKER_DISTANCE, { { { 30.62f, -21.49f }, { 47.75f, -11.76f }, { 17.68f, 1.72f }, { 9.34f, 3.05f } } } },
	{ ComponentId::ATTACKER_COORDINATION, { { { 51.76f, -2.02f }, { 85.84f, 0.97f } } } },
	{ ComponentId::PAWN_STORM_STRENGTH, { { { -6.08f, 6.72f }, { 5.4f, 0.09f }, { 53.5f, -31.11f }, { -56.92f, -61.14f } } } },
	{ ComponentId::KING_PAWN_PROXIMITY, { { { 7.37f, 5.9f }, { 1.17f, 7.16f }, { 4.77f, 2.61f }, { 53.26f, 45.55f }, { -11.02f, 16.16f }, { -16.45f, 8.9f } } } },
	{ ComponentId::KING_KEY_SQUARES_OCCUPANCY, { { { 28.35f, 64.07f } } } },
	{ ComponentId::KNIGHTS_DEVELOPED, { { { -8.98f, -27.17f } } } },
	{ ComponentId::BISHOPS_DEVELOPED, { { { -6.27f, -6.29f } } } },
	{ ComponentId::CENTRAL_ROOKS, { { { 11.4f, -12.04f } } } },
	{ ComponentId::QUEEN_EXPOSURE, { { { -6.7f, 30.6f }, { -10.88f, -17.09f } } } },
	{ ComponentId::THREATS_MVV_LVA, { { { 5.52f, 35.67f }, { 28.95f, 33.82f }, { 41.45f, 32.77f }, { 28.41f, 23.14f }, { 57.98f, -31.16f }, { 50.83f, 37.69f }, { 53.67f, 41.89f } } } },
	{ ComponentId::PAWN_HARASSMENT, { { { 65.31f, 20.17f }, { 75.54f, 36.68f }, { 73.95f, 0.35f }, { 71.8f, -17.89f } } } },
	{ ComponentId::SAFE_CHECKS, { { { 104.33f, -6.51f }, { 36.06f, 10.62f }, { 90.95f, -6.79f }, { 59.02f, -0.3f } } } },
	{ ComponentId::CENTER_CONTROL, { { { 5.3f, -8.64f }, { 5.56f, 1.77f }, { 5.54f, 2.34f }, { 2.07f, 0.81f }, { 5.28f, 4.55f } } } },
	{ ComponentId::BASE_CONTROL, { { { 4.27f, 3.91f } } } },
	{ ComponentId::PAWN_CHAINS, { { { 1.1f, -0.44f } } } },
	{ ComponentId::DOUBLED_PAWNS, { { { 9.78f, -28.92f } } } },
	{ ComponentId::ISOLATED_PAWNS, { { { -12.06f, -2.61f } } } },
	{ ComponentId::BACKWARDS_PAWNS, { { { -17.19f, -2.62f } } } },
	{ ComponentId::PAWN_ISLANDS, { { { -19.5f, 12.44f } } } },
	{ ComponentId::PASSED_PAWNS, { { { 11.46f, 31.14f }, { 7.56f, 8.62f } } } },
	{ ComponentId::C_AND_D_PAWNS, { { { 38.44f, 9.84f } } } },
	{ ComponentId::PRESSURE_ON_WEAKNESS, { { { -4.18f, 21.78f }, { -0.71f, 12.46f }, { 2.7f, 19.05f }, { 3.63f, -0.88f } } } },
	{ ComponentId::OUTPOST_SQUARES, { { { 1.54f, -0.56f }, { -1.61f, 2.86f }, { 2.81f, 3.63f } } } },
	{ ComponentId::PAWN_BREAKS, { { { -0.31f, 8.43f } } } },
	{ ComponentId::PAWN_LEVERS, { { { 1.01f, 7.25f } } } },
	{ ComponentId::PASS_CANDIDATES, { { { 8.02f, 8.21f } } } },
	{ ComponentId::PASSED_PAWN_ADVANCEMENT, { { { -8.82f, -26.4f }, { -15.11f, -21.93f }, { -6.09f, 4.16f }, { 18.8f, 35.05f }, { 58.57f, 123.72f }, { 140.88f, 194.55f } } } },
	{ ComponentId::PASSED_PAWN_PATH, { { { -0.06f, 8.91f }, { 12.67f, -20.33f } } } },
	{ ComponentId::ROOKS_BEHIND_PASSED_PAWNS, { { { 6.52f, 17.78f }, { 38.87f, 35.37f } } } },
	{ ComponentId::PASSED_PAWNS_ON_BAD_BISHOP_COLOR, { { { 14.31f, -13.13f } } } },
	{ ComponentId::KNIGHTS_ON_OUTPOSTS, { { { 31.85f, 21.21f } } } },
	{ ComponentId::KNIGHT_MOBILITY, { { { 0.12f, 0.11f }, { 8.44f, 2.23f }, { 2.05f, 0.83f } } } },
	{ ComponentId::FIANCHETTOED_BISHOPS, { { { 12.37f, -15.33f } } } },
	{ ComponentId::GOOD_BAD_BISHOP, { { { -0.07f, -3.19f }, { 5.34f, 2.68f } } } },
	{ ComponentId::BISHOP_PAIR, { { { 50.69f, 65.83f } } } },
	{ ComponentId::BISHOP_MOBILITY, { { { -0.17f, -0.13f }, { 4.21f, 0.95f }, { 4.82f, 0.41f } } } },
	{ ComponentId::CONNECTED_ROOKS, { { { 8.75f, 14.64f } } } },
	{ ComponentId::ROOK_ON_OPEN_FILE, { { { 36.35f, 8.82f } } } },
	{ ComponentId::ROOK_ON_SEMI_OPEN_FILE, { { { 13.31f, 4.31f } } } },
	{ ComponentId::ROOK_ON_SEVENTH, { { { 14.74f, 18.44f } } } },
	{ ComponentId::LIFTED_ROOK, { { { 4.24f, -6.11f } } } },
	{ ComponentId::ROOK_MOBILITY, { { { 0.03f, 0.07f }, { 3.41f, 1.28f }, { 3.17f, 0.38f } } } },
	{ ComponentId::BLOCKADE_SQUARES, { { { 26.22f, 57.88f }, { 24.13f, 69.65f }, { 12.32f, 34.41f }, { 1.04f, 14.91f }, { 80.03f, 40.04f } } } },
	{ ComponentId::PINS, { { { 8.53f, 25.06f }, { 17.81f, 33.47f }, { 12.73f, 19.71f } } } },
	{ ComponentId::X_RAY_ATTACKS, { { { 18.31f, 0.1f }, { 74.33f, 219.5f } } } },
	{ ComponentId::LONG_DIAGONALS, { { { 1.12f, -3.08f }, { -5.36f, 3.58f } } } },
	{ ComponentId::BATTERIES, { { { 28.55f, 21.36f }, { 10.54f, 5.61f } } } },
});

#endif //!INCLUDED__CHESS_ENGINE__TUNED_WEIGHTS_HPP
