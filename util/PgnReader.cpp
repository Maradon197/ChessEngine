#include "PgnReader.hpp"

#include <cctype>
#include <cstddef>

#include "BoardState.hpp"
#include "Bitboard.hpp"
#include "LegalMoveGenerator.hpp"

namespace {

//same layout as gui/MoveBits.hpp, which util can't see
constexpr Move CASTLE_FLAG = 1u << 12;
constexpr Move PROMOTION_FLAG = 1u << 14;

Square getSource(Move move) { return static_cast<Square>(move & 0x3F); }
Square getDestination(Move move) { return static_cast<Square>((move >> 6) & 0x3F); }
int getFile(Square square) { return square % 8; }
int getRank(Square square) { return square / 8; }

PieceType getPromotionType(Move move) {
	const PieceType type = static_cast<PieceType>((move >> 15) & 0x7);
	return (type < KNIGHT || type > QUEEN) ? QUEEN : type;	//same fallback as BoardState::makeMove
}

PieceType getPieceTypeAt(const Position& position, Color color, Square square) {
	for (int type = PAWN; type <= KING; ++type) {
		if (position.pieces[color][type] & BB::oneSquareBB(square)) {
			return static_cast<PieceType>(type);
		}
	}
	return NONE;
}

PieceType getPieceTypeFromLetter(char letter) {
	switch (letter) {
	case 'N': return KNIGHT;
	case 'B': return BISHOP;
	case 'R': return ROOK;
	case 'Q': return QUEEN;
	case 'K': return KING;
	default: return NONE;
	}
}

bool isResultToken(const std::string& token) {
	return token == "1-0" || token == "0-1" || token == "1/2-1/2" || token == "*";
}

GameResult getResultFromToken(const std::string& token) {
	if (token == "1-0") return GameResult::WHITE_WIN;
	if (token == "0-1") return GameResult::BLACK_WIN;
	if (token == "1/2-1/2") return GameResult::DRAW;
	return GameResult::NONE;
}

//one SAN move ("Nbd7", "exd8=Q+", "O-O-O", "0-0") among the legal moves, 0 when none or several fit
Move findMove(std::string san, const MoveList& legalMoves, const Position& position, std::string& error) {
	//annotations and check marks don't say anything about the move
	while (!san.empty() && (san.back() == '+' || san.back() == '#' || san.back() == '!' || san.back() == '?')) {
		san.pop_back();
	}
	const std::size_t ep = san.find("e.p.");
	if (ep != std::string::npos) {
		san.erase(ep);
	}

	std::vector<Move> fits;
	const auto keep = [&](auto&& matches) {
		for (std::size_t index = 0; index < legalMoves.count; ++index) {
			if (matches(legalMoves.moves[index])) {
				fits.push_back(legalMoves.moves[index]);
			}
		}
	};

	if (san == "O-O" || san == "0-0" || san == "O-O-O" || san == "0-0-0") {
		const int file = san.size() == 3 ? 6 : 2;	//king to g or c
		keep([&](Move move) { return (move & CASTLE_FLAG) != 0 && getFile(getDestination(move)) == file; });
	} else {
		PieceType piece = PAWN;
		std::size_t begin = 0;
		if (!san.empty() && getPieceTypeFromLetter(san[0]) != NONE) {
			piece = getPieceTypeFromLetter(san[0]);
			begin = 1;
		}
		//promotion: "e8=Q" or "e8Q"
		PieceType promotion = NONE;
		const std::size_t equals = san.find('=');
		if (equals != std::string::npos) {
			promotion = equals + 1 < san.size() ? getPieceTypeFromLetter(san[equals + 1]) : NONE;
			san.erase(equals);
		} else if (piece == PAWN && !san.empty() && getPieceTypeFromLetter(san.back()) != NONE) {
			promotion = getPieceTypeFromLetter(san.back());
			san.pop_back();
		}
		//what's left: [disambiguation][x]destination
		std::string rest;
		for (std::size_t index = begin; index < san.size(); ++index) {
			if (san[index] != 'x' && san[index] != ':' && san[index] != '-') {
				rest += san[index];
			}
		}
		if (rest.size() < 2 || rest[rest.size() - 2] < 'a' || rest[rest.size() - 2] > 'h'
			|| rest.back() < '1' || rest.back() > '8') {
			error = "not a move";
			return 0;
		}
		const int destinationFile = rest[rest.size() - 2] - 'a';
		const int destinationRank = rest.back() - '1';
		int sourceFile = -1;
		int sourceRank = -1;
		for (std::size_t index = 0; index + 2 < rest.size(); ++index) {
			if (rest[index] >= 'a' && rest[index] <= 'h') sourceFile = rest[index] - 'a';
			else if (rest[index] >= '1' && rest[index] <= '8') sourceRank = rest[index] - '1';
			else {
				error = "not a move";
				return 0;
			}
		}
		keep([&](Move move) {
			const Square source = getSource(move);
			const Square destination = getDestination(move);
			if (getFile(destination) != destinationFile || getRank(destination) != destinationRank) return false;
			if (getPieceTypeAt(position, position.side_to_move, source) != piece) return false;
			if (sourceFile >= 0 && getFile(source) != sourceFile) return false;
			if (sourceRank >= 0 && getRank(source) != sourceRank) return false;
			if (piece == KING && (move & CASTLE_FLAG) != 0) return false;	//castling is written as O-O
			const bool promotes = (move & PROMOTION_FLAG) != 0;
			if (promotes) {
				return getPromotionType(move) == (promotion == NONE ? QUEEN : promotion);
			}
			return promotion == NONE;
		});
	}

	if (fits.size() == 1) {
		return fits.front();
	}
	error = fits.empty() ? "illegal move" : "ambiguous move";
	return 0;
}

} // !namespace

std::string PgnReader::Game::getTag(const std::string& name) const {
	for (const auto& [tag, value] : tags) {
		if (tag == name) {
			return value;
		}
	}
	return {};
}

PgnReader::Game PgnReader::read(const std::string& text) {
	Game game;
	std::size_t index = 0;
	const std::size_t size = text.size();
	const auto skipSpace = [&] {
		while (index < size && std::isspace(static_cast<unsigned char>(text[index]))) ++index;
	};

	//tags: [Name "value"]
	skipSpace();
	while (index < size && text[index] == '[') {
		++index;
		std::string name;
		while (index < size && !std::isspace(static_cast<unsigned char>(text[index])) && text[index] != '"' && text[index] != ']') {
			name += text[index++];
		}
		skipSpace();
		std::string value;
		if (index < size && text[index] == '"') {
			++index;
			while (index < size && text[index] != '"') {
				if (text[index] == '\\' && index + 1 < size) ++index;
				value += text[index++];
			}
			++index;
		}
		while (index < size && text[index] != ']' && text[index] != '\n') ++index;
		if (index < size && text[index] == ']') ++index;
		if (!name.empty()) {
			game.tags.emplace_back(name, value);
		}
		skipSpace();
	}

	if (game.getTag("SetUp") == "1" || !game.getTag("FEN").empty()) {
		game.error = "Games from a custom starting position (FEN tag) can't be imported yet.";
		return game;
	}

	BoardState board;
	board.setStartingPosition();
	LegalMoveGenerator generator{};
	std::string resultToken;

	//move text: tokens between spaces; comments, variations and NAGs are skipped
	int variationDepth = 0;
	while (index < size) {
		const char character = text[index];
		if (std::isspace(static_cast<unsigned char>(character))) {
			++index;
			continue;
		}
		if (character == '{') {
			while (index < size && text[index] != '}') ++index;
			++index;
			continue;
		}
		if (character == ';') {
			while (index < size && text[index] != '\n') ++index;
			continue;
		}
		if (character == '(') {
			++variationDepth;
			++index;
			continue;
		}
		if (character == ')') {
			if (variationDepth > 0) --variationDepth;
			++index;
			continue;
		}
		if (character == '[') {
			break;	//the next game's tags
		}
		std::string token;
		while (index < size && !std::isspace(static_cast<unsigned char>(text[index]))
			&& text[index] != '{' && text[index] != '(' && text[index] != ')' && text[index] != ';') {
			token += text[index++];
		}
		if (variationDepth > 0 || token.empty() || token[0] == '$') {
			continue;
		}
		if (isResultToken(token)) {
			resultToken = token;
			break;
		}
		//move numbers, also glued to the move: "12.", "12...", "12.Nf3"
		if (std::isdigit(static_cast<unsigned char>(token[0])) && token.find('.') != std::string::npos) {
			token.erase(0, token.find_last_of('.') + 1);
			if (token.empty()) {
				continue;
			}
		}

		const Position position = board.getPosition();	//copy: the generator makes and unmakes moves on board
		const MoveList legalMoves = generator.generateLegalMovesInPosition(position, board);
		std::string error;
		const Move move = findMove(token, legalMoves, position, error);
		if (move == 0) {
			const int moveNumber = static_cast<int>(position.fullmove_counter);
			game.error = "Move " + std::to_string(moveNumber) + (position.side_to_move == WHITE ? ". " : "... ")
				+ token + ": " + error + ".";
			return game;
		}
		game.moves.push_back(move);
		board.makeMove(move);
	}

	if (game.moves.empty()) {
		game.error = "No moves found.";
		return game;
	}

	if (resultToken.empty()) {
		resultToken = game.getTag("Result");
	}
	game.status.result = getResultFromToken(resultToken);
	const Position position = board.getPosition();
	const GameStatus onBoard = board.getGameStatus(generator.generateLegalMovesInPosition(position, board));
	if (onBoard.result != GameResult::NONE) {
		game.status = onBoard;
	}
	return game;
}
