#include "MoveExplainer.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

#include "AttackDetector.hpp"
#include "ComponentRegistry.hpp"
#include "Fen.hpp"
#include "MoveBits.hpp"
#include "MoveNotation.hpp"
#include "Positions.hpp"
#include "PrincipleRegistry.hpp"

namespace {

constexpr int MAX_SETTLE_PLIES = 6;	//captures on the destination square played out after the move
constexpr float MIN_SALIENCE = 4.0f;	//centipawns: smaller differences to the baseline never count
constexpr float TRIM_SHARE = 0.1f;	//baseline: the mean without this share of the best and of the worst moves
constexpr float DELAY_TOLERANCE = 0.35f;	//a change has "happened" once it is within this share of its final size
constexpr float MIN_SQUARE_WEIGHT = 5.0f;	//centipawns a piece must matter to be highlighted
constexpr float SQUARE_SHARE = 0.4f;	//...and at least this share of the piece that matters most
constexpr std::size_t MAX_SQUARES = 4;
constexpr float TIE_MARGIN = 2.0f;	//centipawns: moves this close to the best one count as equally good for a principle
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

//only the scores, no evidence: this runs for many positions that are never shown
std::array<float, MoveExplainer::PRINCIPLE_COUNT> getPrincipleScores(const Position& position) {
	const PrincipleResults results = evaluateAllPrinciples(evaluateAllScores(EvalContext{position}));
	std::array<float, MoveExplainer::PRINCIPLE_COUNT> scores{};
	for (const PrincipleInfo& principle : PRINCIPLES) {
		scores[static_cast<std::size_t>(principle.id)] = results[principle.id].score;
	}
	return scores;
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

//the exchange on square the way a static exchange evaluation would play it: both sides take back with their
//cheapest piece, and each capture only happens if it doesn't lose material against the rest of the sequence
std::vector<Move> findExchange(const BoardState& board, LegalMoveGenerator& generator, Square square) {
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
	std::size_t played = 0;
	while (played < sequence.size() && won[played] - value[played + 1] >= 0) {
		++played;	//this side takes back
	}
	sequence.resize(played);
	return sequence;
}

//the principle's value in position, from color's view
float getPrincipleValue(std::size_t principle, const Position& position, Color color) {
	const float value = PRINCIPLES[principle].evaluate(evaluateAllScores(EvalContext{position})).score;
	return position.side_to_move == color ? value : -value;
}

//how much each square's piece (kings stay) matters for the principle: its value with and without the piece
std::array<float, 64> getPieceWeights(std::size_t principle, const Position& position, Color color) {
	std::array<float, 64> weights{};
	const float full = getPrincipleValue(principle, position, color);
	for (int square = 0; square < 64; ++square) {
		const Bitboard bit = Bitboard{1} << square;
		if (!(position.total_occupancy & bit)) continue;
		Position without = position;
		for (int side = WHITE; side <= BLACK; ++side) {
			for (int type = PAWN; type < KING; ++type) {
				without.pieces[side][type] &= ~bit;
			}
			without.color_occupancy[side] &= ~bit | position.pieces[side][KING];
		}
		without.total_occupancy = without.color_occupancy[WHITE] | without.color_occupancy[BLACK];
		if (without.total_occupancy == position.total_occupancy) continue;	//a king
		weights[square] = std::abs(full - getPrincipleValue(principle, without, color));
	}
	return weights;
}

} // !namespace

MoveExplainer::PositionAnalysis MoveExplainer::analyse(const BoardState& board, LegalMoveGenerator& generator) {
	PositionAnalysis analysis;
	analysis.position = board.getPosition();
	const Color mover = analysis.position.side_to_move;
	analysis.before = getPrincipleScores(analysis.position);
	const int materialBefore = getMaterialBalance(analysis.position, mover);

	BoardState work = board;
	const Position position = analysis.position;	//copy: the generator makes and unmakes moves on work
	const MoveList legal = generator.generateLegalMovesInPosition(position, work);
	analysis.moves.reserve(legal.count);
	for (std::size_t index = 0; index < legal.count; ++index) {
		const Move move = legal.moves[index];
		BoardState after = board;
		after.makeMove(move);
		for (Move capture : findExchange(after, generator, moveBits::getDestination(move))) {
			after.makeMove(capture);
		}
		const Position& settled = after.getPosition();
		const Vector values = getPrincipleScores(settled);
		const float sign = settled.side_to_move == mover ? 1.0f : -1.0f;	//the values are from the side to move's view

		MoveDeltas deltas;
		deltas.move = move;
		for (std::size_t principle = 0; principle < PRINCIPLE_COUNT; ++principle) {
			deltas.deltas[principle] = sign * values[principle] - analysis.before[principle];
		}
		deltas.materialGain = getMaterialBalance(settled, mover) - materialBefore;
		analysis.moves.push_back(deltas);
	}

	//per principle the mean over the moves, without the extremes on both ends
	std::vector<float> column(analysis.moves.size());
	const std::size_t trimmed = static_cast<std::size_t>(TRIM_SHARE * static_cast<float>(column.size()));
	for (std::size_t principle = 0; principle < PRINCIPLE_COUNT && !column.empty(); ++principle) {
		for (std::size_t index = 0; index < column.size(); ++index) {
			column[index] = analysis.moves[index].deltas[principle];
		}
		std::sort(column.begin(), column.end());
		float sum = 0;
		for (std::size_t index = trimmed; index < column.size() - trimmed; ++index) {
			sum += column[index];
		}
		analysis.baseline[principle] = sum / static_cast<float>(column.size() - 2 * trimmed);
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
					const float salience = move.deltas[principle] - analysis.baseline[principle];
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

void MoveExplainer::prepare(const BoardState& board) {
	if (!valid || !isSamePosition(board.getPosition(), current.position)) {
		current = analyse(board, generator);
		valid = true;
	}
}

//the legal move behind an arrow; of several promotions the queen
const MoveExplainer::MoveDeltas* MoveExplainer::findMove(Move move) const {
	const MoveDeltas* found = nullptr;
	for (const MoveDeltas& candidate : current.moves) {
		if (candidate.move == move) {
			return &candidate;
		}
		if (moveBits::getFromTo(candidate.move) == moveBits::getFromTo(move)
			&& (!found || (moveBits::isPromotion(candidate.move) && moveBits::getPromotionType(candidate.move) == QUEEN))) {
			found = &candidate;
		}
	}
	return found;
}

std::vector<Position> MoveExplainer::playOut(const BoardState& board, Move move) {
	std::vector<Position> line;
	BoardState after = board;
	after.makeMove(move);
	line.push_back(after.getPosition());
	for (Move capture : findExchange(after, generator, moveBits::getDestination(move))) {
		after.makeMove(capture);
		line.push_back(after.getPosition());
	}
	return line;
}

MoveExplanation MoveExplainer::explain(const BoardState& board, Move move, const Enabled& enabled) {
	prepare(board);
	MoveExplanation explanation;
	const MoveDeltas* found = findMove(move);
	if (!found) {
		return explanation;	//move 0: not a legal move here
	}

	explanation.move = found->move;
	explanation.label = MoveNotation::buildMoveString(found->move, current.position);
	explanation.winsMaterial = found->materialGain > 0;

	const Vector& scales = getScales();
	for (std::size_t principle = 0; principle < PRINCIPLE_COUNT; ++principle) {
		if (!enabled[principle]) {
			explanation.allPrinciplesEnabled = false;
			continue;
		}
		const float salience = found->deltas[principle] - current.baseline[principle];
		if (std::abs(salience) < MIN_SALIENCE) continue;
		const float strength = salience / scales[principle];
		if (std::abs(strength) < MIN_STRENGTH) continue;

		const PrincipleInfo& info = PRINCIPLES[principle];
		PrincipleReason reason{info.id, std::string(info.title), std::string(info.description), strength, 0};
		(strength > 0 ? explanation.reasons : explanation.objections).push_back(std::move(reason));
	}

	const auto stronger = [](const PrincipleReason& first, const PrincipleReason& second) {
		return std::abs(first.strength) > std::abs(second.strength);
	};
	std::sort(explanation.reasons.begin(), explanation.reasons.end(), stronger);
	std::sort(explanation.objections.begin(), explanation.objections.end(), stronger);
	if (explanation.reasons.size() > MAX_REASONS) explanation.reasons.resize(MAX_REASONS);
	if (explanation.objections.size() > MAX_OBJECTIONS) explanation.objections.resize(MAX_OBJECTIONS);

	//when did each listed change happen: right with the move, or only later in the exchange
	const std::vector<Position> line = playOut(board, found->move);
	for (std::vector<PrincipleReason>* rows : {&explanation.reasons, &explanation.objections}) {
		for (PrincipleReason& row : *rows) {
			row.delayPlies = findDelay(static_cast<std::size_t>(row.id), *found, line);
		}
	}
	return explanation;
}

int MoveExplainer::findDelay(std::size_t principle, const MoveDeltas& move, const std::vector<Position>& line) const {
	const Color mover = current.position.side_to_move;
	const float total = move.deltas[principle];
	for (std::size_t ply = 0; ply + 1 < line.size(); ++ply) {
		const float change = getPrincipleValue(principle, line[ply], mover) - current.before[principle];
		if (std::abs(change - total) <= DELAY_TOLERANCE * std::abs(total)) {
			return static_cast<int>(ply);
		}
	}
	return static_cast<int>(line.size()) - 1;
}

MoveExplainer::Illustration MoveExplainer::illustrate(const BoardState& board, Move move, PrincipleId principleId, bool objection) {
	Illustration illustration;
	prepare(board);
	const MoveDeltas* found = findMove(move);
	const auto principle = static_cast<std::size_t>(principleId);
	if (!found || principle >= PRINCIPLE_COUNT) {
		return illustration;
	}

	//arrow: the move itself, or for an objection the move this principle would have liked best; many moves are
	//often equally fine for one principle, then the one all principles together like most
	Move arrow = found->move;
	if (objection) {
		float best = -1e9f;
		for (const MoveDeltas& candidate : current.moves) {
			best = std::max(best, candidate.deltas[principle]);
		}
		if (best >= found->deltas[principle] + MIN_SALIENCE) {
			const Vector& scales = getScales();
			float bestOverall = -1e9f;
			for (const MoveDeltas& candidate : current.moves) {
				if (candidate.deltas[principle] < best - TIE_MARGIN) continue;
				float overall = 0;
				for (std::size_t other = 0; other < PRINCIPLE_COUNT; ++other) {
					overall += (candidate.deltas[other] - current.baseline[other]) / scales[other];
				}
				if (overall > bestOverall) {
					bestOverall = overall;
					arrow = candidate.move;
				}
			}
		}
	}
	illustration.arrows.push_back(arrow);

	//squares: the pieces whose weight for the principle changed most between before and after the move
	const Color mover = current.position.side_to_move;
	const std::vector<Position> line = playOut(board, found->move);
	const std::array<float, 64> before = getPieceWeights(principle, current.position, mover);
	const std::array<float, 64> after = getPieceWeights(principle, line.back(), mover);
	std::array<float, 64> changes{};
	float strongest = 0;
	for (std::size_t square = 0; square < 64; ++square) {
		changes[square] = std::abs(after[square] - before[square]);
		strongest = std::max(strongest, changes[square]);
	}
	std::vector<Square> squares;
	for (Square square = 0; square < 64; ++square) {
		if (changes[square] >= MIN_SQUARE_WEIGHT && changes[square] >= SQUARE_SHARE * strongest) {
			squares.push_back(square);
		}
	}
	std::sort(squares.begin(), squares.end(), [&](Square first, Square second) { return changes[first] > changes[second]; });
	if (squares.size() > MAX_SQUARES) squares.resize(MAX_SQUARES);

	//only true after the exchange: show the pieces as they will stand then; a ghost replaces its square's highlight
	if (findDelay(principle, *found, line) > 0) {
		const Position& now = current.position;
		const Position& then = line.back();
		for (Square square = 0; square < 64; ++square) {
			const Bitboard bit = Bitboard{1} << square;
			for (int color = WHITE; color <= BLACK; ++color) {
				for (int type = PAWN; type <= KING; ++type) {
					const bool before = now.pieces[color][type] & bit;
					const bool after = then.pieces[color][type] & bit;
					if (after && !before) {
						illustration.ghosts.push_back({square, static_cast<Color>(color), static_cast<PieceType>(type)});
					} else if (before && !after) {
						illustration.faded.push_back(square);
					}
				}
			}
		}
		std::erase_if(squares, [&](Square square) {
			return std::any_of(illustration.ghosts.begin(), illustration.ghosts.end(), [square](const GhostPiece& ghost) { return ghost.square == square; });
		});
	}
	illustration.squares = squares;
	return illustration;
}
