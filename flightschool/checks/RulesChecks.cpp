#include <random>

#include "LegalMoveGenerator.hpp"

#include "Fen.hpp"
#include "Internal.hpp"

namespace flightschool {

namespace {
	bool samePosition(const Position& a, const Position& b) {
		for (int color = WHITE; color <= BLACK; ++color) {
			for (int type = PAWN; type <= KING; ++type)
				if (a.pieces[color][type] != b.pieces[color][type]) return false;
			if (a.color_occupancy[color] != b.color_occupancy[color]) return false;
		}
		return a.total_occupancy == b.total_occupancy && a.side_to_move == b.side_to_move
			&& a.castling_rights == b.castling_rights && a.ep_square == b.ep_square
			&& a.reversible_halfmove_clock == b.reversible_halfmove_clock && a.fullmove_counter == b.fullmove_counter;
	}

	//empty = fine, otherwise what is broken
	std::string brokenInvariant(const Position& pos) {
		Bitboard seen = 0;
		for (int color = WHITE; color <= BLACK; ++color) {
			Bitboard colorBits = 0;
			for (int type = PAWN; type <= KING; ++type) {
				if (seen & pos.pieces[color][type]) return "two pieces on one square";
				seen |= pos.pieces[color][type];
				colorBits |= pos.pieces[color][type];
			}
			if (colorBits != pos.color_occupancy[color]) return "color occupancy out of sync";
			if (BB::popCount(pos.pieces[color][KING]) != 1) return "not exactly one king";
			if (pos.pieces[color][PAWN] & 0xFF000000000000FFULL) return "pawn on the first or last rank";
		}
		if (seen != pos.total_occupancy) return "total occupancy out of sync";
		return "";
	}
}

CheckResult checkMakeUnmake(Context& context) {
	CheckResult result;
	std::mt19937 rng(4711);
	LegalMoveGenerator generator;
	std::uint64_t moves = 0;
	int errors = 0;
	std::string firstError;
	const auto fail = [&](const std::string& what) { if (errors++ == 0) firstError = what; };

	const auto& library = getTestPositions();
	constexpr int GAMES = 120, PLIES = 160;
	for (int game = 0; game < GAMES && !context.cancelled(); ++game) {
		if (game % 20 == 0) context.report("game " + std::to_string(game + 1) + " of " + std::to_string(GAMES));
		BoardState board = boardFromFen(library[game % library.size()].fen);
		for (int ply = 0; ply < PLIES; ++ply) {
			const Position before = board.getPosition();
			const MoveList legal = generator.generateLegalMovesInPosition(before, board);
			if (!samePosition(before, board.getPosition())) fail("legal move generation changed the board: " + fen::build(before));
			if (legal.count == 0) break;
			//every move must be undone exactly
			for (std::size_t i = 0; i < legal.count; ++i) {
				board.makeMove(legal.moves[i]);
				++moves;
				const std::string broken = brokenInvariant(board.getPosition());
				if (!broken.empty()) fail(broken + " after " + fen::moveToUci(legal.moves[i]) + " in " + fen::build(before));
				if (board.getPosition().side_to_move == before.side_to_move) fail("side to move not switched after " + fen::moveToUci(legal.moves[i]));
				board.unmakeMove();
				if (!samePosition(before, board.getPosition())) fail("unmake didn't restore " + fen::build(before) + " after " + fen::moveToUci(legal.moves[i]));
			}
			board.makeMove(legal.moves[rng() % legal.count]);
		}
	}
	result.status = errors ? Status::FAIL : Status::PASS;
	result.summary = errors ? std::to_string(errors) + " errors, first: " + firstError
		: formatCount(static_cast<double>(moves)) + " moves made and unmade in " + std::to_string(GAMES) + " random games, board always consistent";
	result.blocks.push_back(Note{ "Each position of a random game: every legal move is made, the board invariants are checked "
		"(one king each, no overlapping pieces, occupancies in sync, no pawns on the back ranks), and unmake must restore the position bit for bit." });
	return result;
}

CheckResult checkGameEnd(Context&) {
	CheckResult result;
	struct Case { const char* name; const char* fen; std::vector<const char*> moves; GameEndingReason expected; };
	const std::vector<Case> cases = {
		{ "Fool's mate", "rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3", {}, GameEndingReason::CHECKMATE },
		{ "Stalemate", "7k/5Q2/6K1/8/8/8/8/8 b - - 0 1", {}, GameEndingReason::STALEMATE },
		{ "K+N vs K", "8/8/4k3/8/8/3NK3/8/8 w - - 0 1", {}, GameEndingReason::INSUFFICIENT_MATERIAL },
		{ "K+B vs K+B, same colour", "8/8/2b1k3/8/8/3BK3/8/8 w - - 0 1", {}, GameEndingReason::INSUFFICIENT_MATERIAL },
		{ "K+B vs K+B, opposite colours", "8/8/3b1k2/8/8/3BK3/8/8 w - - 0 1", {}, GameEndingReason::NONE },
		{ "K+R vs K", "8/8/4k3/8/8/3RK3/8/8 w - - 0 1", {}, GameEndingReason::NONE },
		{ "50 moves (halfmove clock 100)", "4k3/8/8/8/8/8/4P3/R3K3 w - - 100 80", {}, GameEndingReason::FIFTY_MOVE_RULE },
		{ "Halfmove clock 99", "4k3/8/8/8/8/8/4P3/R3K3 w - - 99 80", {}, GameEndingReason::NONE },
		{ "Threefold (knights out and back twice)", fen::START, { "g1f3", "g8f6", "f3g1", "f6g8", "g1f3", "g8f6", "f3g1", "f6g8" }, GameEndingReason::REPETITION },
		{ "Twofold is no draw yet", fen::START, { "g1f3", "g8f6", "f3g1", "f6g8" }, GameEndingReason::NONE },
		{ "Start position", fen::START, {}, GameEndingReason::NONE },
	};
	const auto reasonName = [](GameEndingReason reason) -> std::string {
		switch (reason) {
		case GameEndingReason::CHECKMATE: return "checkmate";
		case GameEndingReason::STALEMATE: return "stalemate";
		case GameEndingReason::REPETITION: return "repetition";
		case GameEndingReason::FIFTY_MOVE_RULE: return "fifty moves";
		case GameEndingReason::INSUFFICIENT_MATERIAL: return "insufficient material";
		case GameEndingReason::NONE: return "game goes on";
		default: return "other";
		}
	};
	Table table{ "Game end detection", { "Case", "Expected", "Detected" }, {}, {} };
	int wrong = 0;
	LegalMoveGenerator generator;
	for (const Case& c : cases) {
		BoardState board = boardFromFen(c.fen);
		bool replayed = true;
		for (const char* uci : c.moves) {
			const std::optional<Move> move = findLegalMove(board, uci);
			if (!move) { replayed = false; break; }
			board.makeMove(*move);
		}
		const Position pos = board.getPosition();
		const GameEndingReason detected = replayed ? board.getGameStatus(generator.generateLegalMovesInPosition(pos, board)).reason : GameEndingReason::NONE;
		const bool ok = replayed && detected == c.expected;
		if (!ok) ++wrong;
		table.rows.push_back({ c.name, reasonName(c.expected), replayed ? reasonName(detected) : "move sequence illegal" });
		table.rowStatus.push_back(ok ? Status::PASS : Status::FAIL);
	}
	result.blocks.push_back(table);
	result.status = wrong ? Status::FAIL : Status::PASS;
	result.summary = wrong ? std::to_string(wrong) + " of " + std::to_string(cases.size()) + " cases wrong" : "all " + std::to_string(cases.size()) + " cases detected correctly";
	return result;
}

CheckResult checkFenRoundTrip(Context&) {
	CheckResult result;
	int wrong = 0, count = 0;
	std::string example;
	const auto test = [&](std::string_view text) {
		++count;
		const std::optional<Position> pos = fen::parse(std::string(text));
		const bool ok = pos && fen::build(*pos) == text && fen::build(fen::mirror(fen::mirror(*pos))) == text;
		if (!ok && wrong++ == 0) example = std::string(text);
	};
	for (const TestPosition& position : getTestPositions()) test(position.fen);
	for (const TacticPosition& position : getTacticPositions()) test(position.fen);
	for (const Position& pos : randomPositions(10, 60, 7)) test(fen::build(pos));
	result.status = wrong ? Status::FAIL : Status::PASS;
	result.summary = wrong ? std::to_string(wrong) + " FENs don't survive parse → build, e.g. " + example
		: "all " + std::to_string(count) + " FENs survive parse → build and mirroring twice";
	result.blocks.push_back(Note{ "Tests Flight School's own FEN code: everything else here relies on it." });
	return result;
}

} // !namespace flightschool
