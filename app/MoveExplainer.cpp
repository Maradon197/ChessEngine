#include "MoveExplainer.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

#include "AttackDetector.hpp"
#include "Fen.hpp"
#include "MoveBits.hpp"
#include "MoveNotation.hpp"
#include "Positions.hpp"
#include "PrincipleRegistry.hpp"

namespace {

constexpr int MAX_SETTLE_PLIES = 6;	//captures on the destination square played out after the move
constexpr float MIN_SALIENCE = 4.0f;	//centipawns: smaller differences to the median never count
constexpr float MIN_STRENGTH = 1.0f;	//in typical saliences of the principle
constexpr float MIN_SCALE = 5.0f;	//centipawns: a principle that hardly ever changes still needs a real difference
constexpr std::size_t MAX_REASONS = 3;
constexpr std::size_t MAX_OBJECTIONS = 2;
constexpr int SAMPLE_STRIDE = 3;	//scales: every third child of each Flight School position joins the sample
constexpr int MATERIAL[] = {1, 3, 3, 5, 9, 0};

int getMaterial(const Position& position, Color color) {
	int total = 0;
	for (int type = PAWN; type < KING; ++type) {
		total += MATERIAL[type] * std::popcount(position.pieces[color][type]);
	}
	return total;
}

int getMaterialBalance(const Position& position, Color color) {
	return getMaterial(position, color) - getMaterial(position, color == WHITE ? BLACK : WHITE);
}

int getPieceType(const Position& position, Color color, Square square) {
	const Bitboard bit = Bitboard{1} << square;
	for (int type = PAWN; type <= KING; ++type) {
		if (position.pieces[color][type] & bit) return type;
	}
	return -1;
}

bool isTestPrinciple(std::size_t index) {
	return PRINCIPLES[index].calculateScore == principles::thisReturnsZeroPointFive;
}

bool isSamePosition(const Position& first, const Position& second) {
	return std::memcmp(first.pieces, second.pieces, sizeof(first.pieces)) == 0
		&& first.side_to_move == second.side_to_move
		&& first.castling_rights == second.castling_rights
		&& first.ep_square == second.ep_square;
}

//the cheapest legal capture on square (of several promotions the queen), 0 if there is none
Move findCheapestCapture(BoardState& board, LegalMoveGenerator& generator, Square square) {
	const Position position = board.getPosition();	//copy: the generator makes and unmakes moves on board
	const MoveList moves = generator.generateLegalMovesInPosition(position, board);
	Move cheapest = 0;
	int cheapestType = KING + 1;
	for (std::size_t index = 0; index < moves.count; ++index) {
		const Move move = moves.moves[index];
		if (moveBits::getDestination(move) != square || !moveBits::isCapture(move)) continue;
		const int type = getPieceType(position, position.side_to_move, moveBits::getSource(move));
		if (type < cheapestType || (type == cheapestType && moveBits::isPromotion(move) && moveBits::getPromotionType(move) == QUEEN)) {
			cheapest = move;
			cheapestType = type;
		}
	}
	return cheapest;
}

//plays out the exchange on square the way a static exchange evaluation would: both sides take back with their
//cheapest piece, and each capture only happens if it doesn't lose material against the rest of the sequence
void settleExchange(BoardState& board, LegalMoveGenerator& generator, Square square) {
	//the full sequence with the cheapest piece each time, and what every capture wins
	std::vector<Move> sequence;
	std::vector<int> won;
	BoardState trial = board;
	for (int ply = 0; ply < MAX_SETTLE_PLIES; ++ply) {
		const Move capture = findCheapestCapture(trial, generator, square);
		if (capture == 0) break;
		const Position& position = trial.getPosition();
		const int victim = getPieceType(position, position.side_to_move == WHITE ? BLACK : WHITE, square);
		if (victim < 0 || victim == KING) break;
		sequence.push_back(capture);
		won.push_back(MATERIAL[victim] + (moveBits::isPromotion(capture) ? MATERIAL[moveBits::getPromotionType(capture)] - MATERIAL[PAWN] : 0));
		trial.makeMove(capture);
	}

	//from the end: a capture is worth what it wins minus what the opponent gets back afterwards, or 0 if skipped
	std::vector<int> value(sequence.size() + 1, 0);
	for (std::size_t ply = sequence.size(); ply-- > 0;) {
		value[ply] = std::max(0, won[ply] - value[ply + 1]);
	}
	for (std::size_t ply = 0; ply < sequence.size(); ++ply) {
		if (won[ply] - value[ply + 1] < 0) break;	//this side stops taking back
		board.makeMove(sequence[ply]);
	}
}

} // !namespace

MoveExplainer::PositionAnalysis MoveExplainer::analyse(const BoardState& board, LegalMoveGenerator& generator) {
	PositionAnalysis analysis;
	analysis.position = board.getPosition();
	const Color mover = analysis.position.side_to_move;
	const Vector before = evaluateAll(EvalContext{analysis.position});
	const int materialBefore = getMaterialBalance(analysis.position, mover);

	BoardState work = board;
	const Position position = analysis.position;	//copy: the generator makes and unmakes moves on work
	const MoveList legal = generator.generateLegalMovesInPosition(position, work);
	analysis.moves.reserve(legal.count);
	for (std::size_t index = 0; index < legal.count; ++index) {
		const Move move = legal.moves[index];
		BoardState after = board;
		after.makeMove(move);
		settleExchange(after, generator, moveBits::getDestination(move));
		const Position& settled = after.getPosition();
		const Vector values = evaluateAll(EvalContext{settled});
		const float sign = settled.side_to_move == mover ? 1.0f : -1.0f;	//the values are from the side to move's view

		MoveDeltas deltas;
		deltas.move = move;
		for (std::size_t principle = 0; principle < PRINCIPLE_COUNT; ++principle) {
			deltas.deltas[principle] = sign * values[principle] - before[principle];
		}
		deltas.materialGain = getMaterialBalance(settled, mover) - materialBefore;
		analysis.moves.push_back(deltas);
	}

	std::vector<float> column(analysis.moves.size());
	for (std::size_t principle = 0; principle < PRINCIPLE_COUNT && !column.empty(); ++principle) {
		for (std::size_t index = 0; index < column.size(); ++index) {
			column[index] = analysis.moves[index].deltas[principle];
		}
		const auto middle = column.begin() + static_cast<std::ptrdiff_t>(column.size() / 2);
		std::nth_element(column.begin(), middle, column.end());
		analysis.median[principle] = *middle;
	}
	return analysis;
}

//the typical salience (root mean square) of every principle over Flight School's positions and their children
const MoveExplainer::Vector& MoveExplainer::getScales() {
	static const Vector scales = [] {
		Vector sumOfSquares{};
		std::size_t samples = 0;
		LegalMoveGenerator generator;
		const auto addPosition = [&](const BoardState& board) {
			const PositionAnalysis analysis = analyse(board, generator);
			for (const MoveDeltas& move : analysis.moves) {
				for (std::size_t principle = 0; principle < PRINCIPLE_COUNT; ++principle) {
					const float salience = move.deltas[principle] - analysis.median[principle];
					sumOfSquares[principle] += salience * salience;
				}
			}
			samples += analysis.moves.size();
		};

		for (const TestPosition& test : getTestPositions()) {
			const std::optional<Position> parsed = fen::parse(std::string(test.fen));
			if (!parsed) continue;
			BoardState root;
			root.setPosition(*parsed);
			addPosition(root);

			BoardState work = root;
			const Position position = *parsed;
			const MoveList moves = generator.generateLegalMovesInPosition(position, work);
			for (std::size_t index = 0; index < moves.count; index += SAMPLE_STRIDE) {
				BoardState child = root;
				child.makeMove(moves.moves[index]);
				addPosition(child);
			}
		}

		Vector result{};
		for (std::size_t principle = 0; principle < PRINCIPLE_COUNT; ++principle) {
			const float rms = samples > 0 ? std::sqrt(sumOfSquares[principle] / static_cast<float>(samples)) : 0.0f;
			result[principle] = std::max(rms, MIN_SCALE);
		}
		return result;
	}();
	return scales;
}

MoveExplanation MoveExplainer::explain(const BoardState& board, Move move, const Enabled& enabled) {
	if (!valid || !isSamePosition(board.getPosition(), current.position)) {
		current = analyse(board, generator);
		valid = true;
	}

	//the legal move behind the arrow; of several promotions the queen
	const MoveDeltas* found = nullptr;
	for (const MoveDeltas& candidate : current.moves) {
		if (candidate.move == move) {
			found = &candidate;
			break;
		}
		if (moveBits::getFromTo(candidate.move) == moveBits::getFromTo(move)
			&& (!found || (moveBits::isPromotion(candidate.move) && moveBits::getPromotionType(candidate.move) == QUEEN))) {
			found = &candidate;
		}
	}
	MoveExplanation explanation;
	if (!found) {
		return explanation;	//move 0: not a legal move here
	}

	explanation.move = found->move;
	explanation.label = MoveNotation::buildMoveString(found->move, current.position);
	explanation.winsMaterial = found->materialGain > 0;

	const Vector& scales = getScales();
	for (std::size_t principle = 0; principle < PRINCIPLE_COUNT; ++principle) {
		if (isTestPrinciple(principle)) continue;
		if (!enabled[principle]) {
			explanation.allPrinciplesEnabled = false;
			continue;
		}
		const float salience = found->deltas[principle] - current.median[principle];
		if (std::abs(salience) < MIN_SALIENCE) continue;
		const float strength = salience / scales[principle];
		if (std::abs(strength) < MIN_STRENGTH) continue;

		const PrincipleInfo& info = PRINCIPLES[principle];
		PrincipleReason reason{info.id, std::string(info.title), std::string(info.description), strength};
		(strength > 0 ? explanation.reasons : explanation.objections).push_back(std::move(reason));
	}

	const auto stronger = [](const PrincipleReason& first, const PrincipleReason& second) {
		return std::abs(first.strength) > std::abs(second.strength);
	};
	std::sort(explanation.reasons.begin(), explanation.reasons.end(), stronger);
	std::sort(explanation.objections.begin(), explanation.objections.end(), stronger);
	if (explanation.reasons.size() > MAX_REASONS) explanation.reasons.resize(MAX_REASONS);
	if (explanation.objections.size() > MAX_OBJECTIONS) explanation.objections.resize(MAX_OBJECTIONS);
	return explanation;
}
