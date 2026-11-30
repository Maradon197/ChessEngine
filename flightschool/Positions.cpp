#include "Positions.hpp"

//perft numbers: chessprogramming.org "Perft Results", double checked with python-chess

const std::vector<TestPosition>& getTestPositions() {
	static const std::vector<TestPosition> positions = {
		{ "Start position", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
			"quiet baseline, every opening search starts here", true,
			{ 20, 400, 8902, 197281, 4865609 } },
		{ "Kiwipete", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
			"the movegen torture test: castling both ways, en passant, pins, 48 moves", true,
			{ 48, 2039, 97862, 4085603 } },
		{ "CPW position 3", "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
			"sparse endgame: en passant with pinned pawns, rook checks", true,
			{ 14, 191, 2812, 43238, 674624 } },
		{ "CPW position 4", "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
			"promotions (also capturing ones), castling rights lost through captures", false,
			{ 6, 264, 9467, 422333 } },
		{ "CPW position 5", "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
			"promotion on d8 with capture, discovered checks", false,
			{ 44, 1486, 62379, 2103487 } },
		{ "CPW position 6", "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10",
			"symmetric, calm middlegame with many pieces", false,
			{ 46, 2079, 89890, 3894594 } },
		{ "Italian middlegame", "r1bq1rk1/ppp2ppp/2np1n2/2b1p3/2B1P3/2NP1N2/PPP2PPP/R1BQ1RK1 w - - 0 7",
			"typical quiet opening position (1.e4 e5 2.Nf3 Nc6 3.Bc4 Bc5 ...)", true, {} },
		{ "Queen's Gambit Declined", "r1bq1rk1/pp1nbppp/2p1pn2/3p2B1/2PP4/2N1PN2/PP3PPP/2RQKB1R w K - 0 8",
			"closed centre, slow manoeuvring", false, {} },
		{ "Sicilian English Attack", "r2q1rk1/1p1nbppp/p2pbn2/4p3/4P1P1/1NN1BP2/PPPQ3P/2KR1B1R b - - 0 11",
			"opposite castling, sharp: pawn storms and many captures", true, {} },
		{ "King and pawn ending", "8/8/4k3/8/4P3/4K3/8/8 w - - 0 1",
			"few pieces: search goes deep, quiescence has nothing to do", false, {} },
		{ "Lucena position", "1K1k4/1P6/8/8/8/8/r7/2R5 w - - 0 1",
			"rook ending with a known win, many checks", false, {} },
		{ "Fine #70", "8/k7/3p4/p2P1p2/P2P1P2/8/8/K7 w - - 0 1",
			"locked pawns: the only winning move Kb1 needs ~25 plies (or a transposition table)", true, {} },
	};
	return positions;
}

const std::vector<TacticPosition>& getTacticPositions() {
	static const std::vector<TacticPosition> positions = {
		{ "Back rank mate", "6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1",
			"mate in 1", { "a1a8" }, {}, 2, false },
		{ "Scholar's mate", "r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4",
			"mate in 1 with a capture", { "h5f7" }, {}, 2, false },
		{ "Smothered corner", "6rk/6pp/8/6N1/8/8/1Q6/6K1 w - - 0 1",
			"mate in 1 by a knight", { "g5f7" }, {}, 2, false },
		{ "Rook roller", "7k/8/8/8/8/8/R7/1R5K w - - 0 1",
			"mate in 2, a quiet first move", { "a2a7", "b1b7", "b1g1" }, {}, 4, false },
		{ "Mate, don't stalemate", "7k/5Q2/6K1/8/8/8/8/8 w - - 0 1",
			"mate in 1; ten moves stalemate instead", { "f7e8", "f7f8", "f7g7", "f7h7" },
			{ "f7e6", "f7d5", "f7c4", "f7b3", "f7a2", "g6h6", "g6f6", "g6h5", "g6g5", "g6f5" }, 2, false },
		{ "Hanging queen", "4k3/8/8/3q4/8/8/3R4/4K3 w - - 0 1",
			"free material", { "d2d5" }, {}, 1, false },
		{ "Poisoned pawn", "4k3/8/4p3/3p4/8/8/8/3QK3 w - - 0 1",
			"a defended pawn, taking it loses the queen", {}, { "d1d5" }, 1, false },
		{ "Royal fork", "r3k3/7p/8/3N4/8/8/7P/4K3 w - - 0 1",
			"knight fork with check, the rook falls in quiescence", { "d5c7" }, {}, 2, false },
		{ "Promotion race", "8/P7/8/8/8/8/k7/4K3 w - - 0 1",
			"promote to a queen", { "a7a8q" }, {}, 1, false },
		{ "Fine #70", "8/k7/3p4/p2P1p2/P2P1P2/8/8/K7 w - - 0 1",
			"only Kb1 wins, ~25 plies deep", { "a1b1" }, {}, 25, true },
	};
	return positions;
}
