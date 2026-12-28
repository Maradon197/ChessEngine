#include "AllRawValues.hpp"

#include <algorithm>
#include <cassert>

#include "DataTypes.hpp"
#include "Bitboard.hpp"
#include "AttackTables.hpp"
#include "EngineTypes.hpp"
#include "ComponentHelpers.hpp"

//Claude-written condensation of my components:
//	1. analyzePawns:	everything that only depends on the pawns
//	2. collectAttacks:	ONE loop over the pieces of a side. Remembers what every piece attacks, counts how often each
//						square is attacked and fills in all values that belong to single pieces (mobility, center, ...)
//	3. the rest:		no more searching for attackers, only ANDs of those bitboards + counting bits
//
//US is a template parameter, so the compiler builds one version per color without any "which color?" branches

namespace {
	using Row = std::array<std::int16_t, RAW_VALUES_PER_SIDE>;

	//writes all values of a component
	template <typename... Values>
	inline void put(Row& row, ComponentId id, Values... values) {
		assert(sizeof...(values) == RAW_VALUE_COUNTS[static_cast<std::size_t>(id)]);
		std::size_t slot = RAW_VALUE_OFFSETS[static_cast<std::size_t>(id)];
		((row[slot++] = static_cast<std::int16_t>(values)), ...);
	}
	inline void putAt(Row& row, ComponentId id, std::size_t index, int value) {
		row[RAW_VALUE_OFFSETS[static_cast<std::size_t>(id)] + index] = static_cast<std::int16_t>(value);
	}

	inline int count(Bitboard bb) { return BB::popCount(bb); }
	inline bool hasTwoOrMore(Bitboard bb) { return bb & (bb - 1); }

	//Counts for all 64 squares at once how many pieces attack them.
	//Each square has a 4 bit binary number, but its bits are spread over 4 bitboards (ones, twos, fours, eights).
	//Adding an attack set is a normal binary addition with carry, done with ANDs and XORs for all squares in parallel
	struct SquareCounter {
		Bitboard ones = 0, twos = 0, fours = 0, eights = 0;

		void add(Bitboard squares) {
			Bitboard carry = ones & squares;
			ones ^= squares;
			Bitboard next_carry = twos & carry;
			twos ^= carry;
			carry = fours & next_carry;
			fours ^= next_carry;
			eights |= carry;	//more than 15 attackers of one side can't happen
		}

		Bitboard atLeastOne() const { return ones | twos | fours | eights; }
		Bitboard atLeastTwo() const { return twos | fours | eights; }
		Bitboard atLeastThree() const { return (ones & twos) | fours | eights; }

		//squares where this counter is higher than the other one: the highest differing bit decides
		Bitboard greaterThan(const SquareCounter& other) const {
			Bitboard greater = eights & ~other.eights;
			Bitboard equal = ~(eights ^ other.eights);
			greater |= equal & fours & ~other.fours;
			equal &= ~(fours ^ other.fours);
			greater |= equal & twos & ~other.twos;
			equal &= ~(twos ^ other.twos);
			return greater | (equal & ones & ~other.ones);
		}
	};

	//what follows from the pawns of both sides alone
	struct PawnInfo {
		Bitboard attacks = 0;
		Bitboard files = 0;		//the complete files with own pawns
		Bitboard passed = 0;
		Bitboard isolated = 0;
		Bitboard backward = 0;
		Bitboard outposts = 0;

		Bitboard weak() const { return isolated | backward; }
	};

	struct AttackInfo {
		SquareCounter counter;				//pieces and pawns, without the king
		Bitboard by_type[6] = {};
		Bitboard by_officers = 0;
		Bitboard by_anyone = 0;				//king included
		Bitboard pawns_with_support = 0;	//own pawns with an own rook or queen looking at them from behind
	};

	struct Board {
		const Position& pos;
		PawnInfo pawns[2];
		AttackInfo attacks[2];
		Bitboard attacks_from[64];	//only filled for squares with an officer on them

		explicit Board(const Position& position) : pos(position) {}	//no zeroing of attacks_from
	};


	//---------------------------------------------------------------- 1. pawns
	template <Color US>
	inline void analyzePawns(Board& board, Row& row) {
		const Position& pos = board.pos;
		const Bitboard own = pos.pieces[US][PAWN];
		const Bitboard enemy = pos.pieces[!US][PAWN];

		PawnInfo& info = board.pawns[US];
		info.attacks = getAllPawnAttacks(US, own);
		info.files = BB::fileFill(own);
		info.passed = ch::passedPawns(pos, US);
		info.isolated = ch::isolatedPawns(pos, US);
		info.backward = ch::backwardPawns(pos, US);
		info.outposts = ch::outpostSquares(pos, US);

		const Bitboard file_row = info.files & BB::rankBB(0);	//one bit per file with own pawns
		const Bitboard blocked = own & BB::forward(!US, enemy);
		const Bitboard advanced = own & ~ch::relative(US, BB::rankBB(0) | BB::rankBB(1) | BB::rankBB(2));

		put(row, ComponentId::LOCKED_CENTER, (blocked & BB::fileBB(3)) && (blocked & BB::fileBB(4)));
		put(row, ComponentId::PAWN_CHAINS, count(own & info.attacks));
		put(row, ComponentId::DOUBLED_PAWNS, count(own & BB::rearSpan(US, own)));
		put(row, ComponentId::ISOLATED_PAWNS, count(info.isolated));
		put(row, ComponentId::BACKWARDS_PAWNS, count(info.backward));
		put(row, ComponentId::PAWN_ISLANDS, count(file_row & ~BB::east(file_row)));
		put(row, ComponentId::PASSED_PAWNS, count(info.passed), count(info.passed & BB::sideways(BB::fileFill(info.passed))));
		put(row, ComponentId::C_AND_D_PAWNS, (advanced & BB::fileBB(3) & BB::east(advanced & BB::fileBB(2))) != 0);
		for (int i = 0; i < 3; ++i)
			putAt(row, ComponentId::OUTPOST_SQUARES, i, count(info.outposts & ch::relative(US, BB::rankBB(3 + i))));
		for (int i = 0; i < 6; ++i)
			putAt(row, ComponentId::PASSED_PAWN_ADVANCEMENT, i, count(info.passed & ch::relative(US, BB::rankBB(1 + i))));

		int candidates = 0;
		Bitboard open_pawns = own & ~BB::rearSpan(US, own | enemy) & ~info.passed;	//no pawn in front of them
		while (open_pawns) {
			const Bitboard pawn = BB::oneSquareBB(BB::popLSB(open_pawns));
			const Bitboard way = ch::pawnAttackSpan(US, pawn);
			const Bitboard helpers = own & BB::sideways(BB::fileFill(pawn)) & ~way;
			if (count(way & enemy) < count(helpers | pawn)) ++candidates;
		}
		put(row, ComponentId::PASS_CANDIDATES, candidates);
	}


	//---------------------------------------------------------------- 2. attacks
	//TYPE: which officers to go through. Everything here belongs to one piece, so it can be counted on the way
	template <Color US, PieceType TYPE>
	inline void collectOfficerAttacks(Board& board, Row& row) {
		const Position& pos = board.pos;
		AttackInfo& info = board.attacks[US];
		const Bitboard enemy_ring = ch::kingRing(pos, !US);
		const Bitboard safe = ~pos.color_occupancy[US] & ~board.pawns[!US].attacks;
		const Bitboard weak_pawns = board.pawns[!US].weak();

		int pieces = 0, harassers = 0, center = 0, pressure = 0;
		int mobility = 0, least_mobility = 64;

		Bitboard left = pos.pieces[US][TYPE];
		while (left) {
			const Square sq = BB::popLSB(left);
			const Bitboard attacks = getPieceAttacks(TYPE, US, sq, pos.total_occupancy);
			board.attacks_from[sq] = attacks;
			info.by_type[TYPE] |= attacks;
			info.counter.add(attacks);

			++pieces;
			harassers += (attacks & enemy_ring) != 0;
			center += count(attacks & ch::CENTER);
			pressure += count(attacks & weak_pawns);
			if constexpr (TYPE != QUEEN) {
				const int squares = count(attacks & safe);
				mobility += squares;
				least_mobility = std::min(least_mobility, squares);
			}
			if constexpr (TYPE == ROOK || TYPE == QUEEN)
				info.pawns_with_support |= attacks & BB::frontSpan(US, BB::oneSquareBB(sq)) & pos.pieces[US][PAWN];
		}
		info.by_officers |= info.by_type[TYPE];

		putAt(row, ComponentId::KING_HARASSERS, TYPE - KNIGHT, harassers);
		putAt(row, ComponentId::CENTER_CONTROL, TYPE - PAWN, center);
		putAt(row, ComponentId::PRESSURE_ON_WEAKNESS, TYPE - KNIGHT, pressure);
		if constexpr (TYPE != QUEEN) {
			constexpr ComponentId MOBILITY = TYPE == KNIGHT ? ComponentId::KNIGHT_MOBILITY
				: TYPE == BISHOP ? ComponentId::BISHOP_MOBILITY : ComponentId::ROOK_MOBILITY;
			put(row, MOBILITY, pieces, mobility, pieces ? least_mobility : 0);
		}
	}

	template <Color US>
	inline void collectAttacks(Board& board, Row& row) {
		const Position& pos = board.pos;
		AttackInfo& info = board.attacks[US];

		//left and right separately, a square can be attacked by two pawns
		const Bitboard in_front = BB::forward(US, pos.pieces[US][PAWN]);
		info.counter.add(BB::west(in_front));
		info.counter.add(BB::east(in_front));
		info.by_type[PAWN] = board.pawns[US].attacks;
		putAt(row, ComponentId::CENTER_CONTROL, 0, count(BB::west(in_front) & ch::CENTER) + count(BB::east(in_front) & ch::CENTER));

		collectOfficerAttacks<US, KNIGHT>(board, row);
		collectOfficerAttacks<US, BISHOP>(board, row);
		collectOfficerAttacks<US, ROOK>(board, row);
		collectOfficerAttacks<US, QUEEN>(board, row);

		info.by_type[KING] = ch::kingRing(pos, US);
		info.by_anyone = info.counter.atLeastOne() | info.by_type[KING];
	}


	//---------------------------------------------------------------- 3. king
	//grows bb by one king move in every direction
	inline Bitboard grow(Bitboard bb) {
		bb |= BB::sideways(bb);
		return bb | BB::north(bb) | BB::south(bb);
	}

	template <Color US>
	inline void castlingValues(const Board& board, Row& row) {
		const Position& pos = board.pos;
		const int rights = US == WHITE ? pos.castling_rights : pos.castling_rights >> 2;	//bit 0: long, bit 1: short
		const bool can_short = rights & 0b10, can_long = rights & 0b01;

		//squares that have to be empty / unattacked, seen from White
		constexpr Bitboard SHORT_EMPTY = ch::relative(US, BB::oneSquareBB(ch::F1) | BB::oneSquareBB(ch::G1));
		constexpr Bitboard SHORT_SAFE = ch::relative(US, BB::oneSquareBB(ch::E1)) | SHORT_EMPTY;
		constexpr Bitboard LONG_SAFE = ch::relative(US, BB::oneSquareBB(ch::C1) | BB::oneSquareBB(ch::D1) | BB::oneSquareBB(ch::E1));
		constexpr Bitboard LONG_EMPTY = ch::relative(US, BB::oneSquareBB(ch::B1) | BB::oneSquareBB(ch::C1) | BB::oneSquareBB(ch::D1));

		const Bitboard attacked = board.attacks[!US].by_anyone;
		put(row, ComponentId::KING_CAN_CASTLE, can_short, can_long,
			can_short && !(pos.total_occupancy & SHORT_EMPTY) && !(attacked & SHORT_SAFE),
			can_long && !(pos.total_occupancy & LONG_EMPTY) && !(attacked & LONG_SAFE));
	}

	template <Color US>
	inline void kingValues(const Board& board, Row& row) {
		const Position& pos = board.pos;
		const SquareCounter& own_attacks = board.attacks[US].counter;
		const SquareCounter& enemy_attacks = board.attacks[!US].counter;
		const Bitboard own_pawns = pos.pieces[US][PAWN], enemy_pawns = pos.pieces[!US][PAWN];
		const Bitboard king = pos.pieces[US][KING], enemy_king = pos.pieces[!US][KING];
		const Bitboard ring = ch::kingRing(pos, US), enemy_ring = ch::kingRing(pos, !US);

		//where he stands
		const Square king_sq = ch::kingSquare(pos, US);
		const int file = BB::getFile(king_sq), rank = BB::getRank(king_sq);
		put(row, ComponentId::KING_CENTRALITY, file < 4 ? 3 - file : file - 4, rank < 4 ? 3 - rank : rank - 4);

		//shield, files and luft
		const Bitboard in_front = BB::forward(US, king | BB::sideways(king));
		put(row, ComponentId::PAWNS_IN_FRONT_OF_KING, count(own_pawns & in_front), count(own_pawns & BB::forward(US, in_front)));

		const Bitboard king_file = BB::fileFill(king) & BB::rankBB(0);	//one bit per file is enough
		const Bitboard no_own_pawns = (king_file | BB::sideways(king_file)) & ~board.pawns[US].files;
		const Bitboard semi_open = no_own_pawns & board.pawns[!US].files, open = no_own_pawns & ~board.pawns[!US].files;
		put(row, ComponentId::OPEN_FILES_AT_KING, (open & king_file) != 0, count(open & ~king_file));
		put(row, ComponentId::SEMI_OPEN_FILES_AT_KING, (semi_open & king_file) != 0, count(semi_open & ~king_file));

		const bool needs_luft = (king & ch::relative(US, BB::rankBB(0))) && (pos.pieces[!US][ROOK] | pos.pieces[!US][QUEEN]);
		put(row, ComponentId::KING_LUFT, needs_luft ? count(in_front & ~pos.total_occupancy & ~board.attacks[!US].by_anyone) : 0);
		castlingValues<US>(board, row);

		//attack on the enemy king, cover of the own one
		put(row, ComponentId::KING_ATTACKERS, count(own_attacks.atLeastOne() & enemy_ring), count(enemy_ring));
		put(row, ComponentId::KING_DEFENDERS, count(enemy_attacks.atLeastOne() & own_attacks.atLeastOne() & ring));
		const int three_or_more = count(own_attacks.atLeastThree() & enemy_ring);
		put(row, ComponentId::ATTACKER_COORDINATION, count(own_attacks.atLeastTwo() & enemy_ring) - three_or_more, three_or_more);

		const bool enemy_king_in_center = enemy_king & (BB::fileBB(3) | BB::fileBB(4));
		const Bitboard storm = enemy_king_in_center ? Bitboard{ 0 } : own_pawns & ch::kingFiles(pos, !US);
		for (int i = 0; i < 4; ++i)
			putAt(row, ComponentId::PAWN_STORM_STRENGTH, i, count(storm & ch::relative(US, BB::rankBB(3 + i))));

		//distances: grow the king's square step by step and see what gets swallowed
		const Bitboard officers = ch::officers(pos, US);
		Bitboard reached = enemy_king;
		for (int i = 0; i < 4; ++i) {
			const Bitboard next = grow(reached);
			putAt(row, ComponentId::ATTACKER_DISTANCE, i, count(officers & next & ~reached));
			reached = next;
		}
		reached = king;
		for (int i = 0; i < 3; ++i) {
			const Bitboard next = grow(reached);
			putAt(row, ComponentId::KING_PAWN_PROXIMITY, i, count(own_pawns & next & ~reached));
			putAt(row, ComponentId::KING_PAWN_PROXIMITY, 3 + i, count(enemy_pawns & next & ~reached));
			reached = next;
		}
	}


	//---------------------------------------------------------------- 3. passed pawns
	//if US's king stands on one of them, this passed pawn promotes by force in a pure pawn ending
	template <Color US>
	inline Bitboard keySquares(Bitboard pawn) {
		if (pawn & (BB::fileBB(0) | BB::fileBB(7)))	//rook pawn: b7 + b8 / g7 + g8
			return BB::fileFill(BB::sideways(pawn)) & ch::relative(US, BB::rankBB(6) | BB::rankBB(7));

		const Bitboard one_ahead = BB::forward(US, pawn), two_ahead = BB::forward(US, one_ahead);
		Bitboard result = two_ahead | BB::sideways(two_ahead);
		if (pawn & ch::relative(US, BB::rankBB(4) | BB::rankBB(5) | BB::rankBB(6) | BB::rankBB(7)))
			result |= one_ahead | BB::sideways(one_ahead);
		return result;
	}

	template <Color US>
	inline void passedPawnValues(const Board& board, Row& row) {
		const Position& pos = board.pos;
		const Bitboard passed = board.pawns[US].passed, enemy_passed = board.pawns[!US].passed;

		int key_squares_taken = 0, own_in_way = 0, enemies_in_way = 0;
		Bitboard left = passed;
		while (left) {
			const Bitboard pawn = BB::oneSquareBB(BB::popLSB(left));
			key_squares_taken += (keySquares<US>(pawn) & pos.pieces[US][KING]) != 0;
			const Bitboard way = BB::frontSpan(US, pawn);
			own_in_way += count(way & pos.color_occupancy[US]);
			enemies_in_way += count(way & pos.color_occupancy[!US] & ~BB::forward(US, pawn));	//directly in front: blockade
		}
		put(row, ComponentId::KING_KEY_SQUARES_OCCUPANCY, key_squares_taken);
		put(row, ComponentId::PASSED_PAWN_PATH, own_in_way, enemies_in_way);

		int bishop_cant_stop = 0;
		const Bitboard enemy_bishop = pos.pieces[!US][BISHOP];
		if (passed && enemy_bishop && !hasTwoOrMore(enemy_bishop)) {
			const Bitboard other_color = enemy_bishop & BB::LIGHT_SQUARES ? ~BB::LIGHT_SQUARES : BB::LIGHT_SQUARES;
			bishop_cant_stop = count(passed & BB::fileFill(ch::relative(US, BB::rankBB(7)) & other_color));
		}
		put(row, ComponentId::PASSED_PAWNS_ON_BAD_BISHOP_COLOR, bishop_cant_stop);

		//rooks behind them
		int behind_own = 0, behind_enemy = 0;
		if (passed | enemy_passed) {
			Bitboard rooks = pos.pieces[US][ROOK];
			while (rooks) {
				const Square sq = BB::popLSB(rooks);
				const Bitboard rook = BB::oneSquareBB(sq), attacks = board.attacks_from[sq];
				behind_own += count(attacks & passed & BB::frontSpan(US, rook));
				behind_enemy += count(attacks & enemy_passed & BB::frontSpan(!US, rook));
			}
		}
		put(row, ComponentId::ROOKS_BEHIND_PASSED_PAWNS, behind_own, behind_enemy);

		//own pieces blocking the enemy's ones
		Bitboard blockaders = 0;
		if (enemy_passed) {
			const Bitboard enemy_pawns = pos.pieces[!US][PAWN];
			const Bitboard pushed = BB::forward(!US, enemy_pawns) & ~pos.total_occupancy;
			blockaders = BB::forward(!US, enemy_passed) & ~getAllPawnAttacks(!US, enemy_pawns | pushed);
		}
		for (int type = KNIGHT; type <= KING; ++type)
			putAt(row, ComponentId::BLOCKADE_SQUARES, type - KNIGHT, count(blockaders & pos.pieces[US][type]));
	}


	//---------------------------------------------------------------- 3. development, initiative, space
	template <Color US>
	inline void developmentValues(const Board& board, Row& row) {
		const Position& pos = board.pos;
		constexpr Bitboard FIRST_RANKS = ch::relative(US, BB::rankBB(0) | BB::rankBB(1));
		const int knights = count(pos.pieces[US][KNIGHT] & ch::relative(US, BB::oneSquareBB(ch::B1) | BB::oneSquareBB(ch::G1)));
		const int bishops = count(pos.pieces[US][BISHOP] & ch::relative(US, BB::oneSquareBB(ch::C1) | BB::oneSquareBB(ch::F1)));
		const int exposed_queens = count(pos.pieces[US][QUEEN] & ~FIRST_RANKS);

		put(row, ComponentId::KNIGHTS_DEVELOPED, knights);
		put(row, ComponentId::BISHOPS_DEVELOPED, bishops);
		put(row, ComponentId::CENTRAL_ROOKS, count(pos.pieces[US][ROOK] & FIRST_RANKS & (BB::fileBB(3) | BB::fileBB(4))));
		put(row, ComponentId::QUEEN_EXPOSURE, exposed_queens, exposed_queens ? knights + bishops : 0);
	}

	template <Color US>
	inline void initiativeValues(const Board& board, Row& row) {
		const Position& pos = board.pos;
		const Bitboard* own = pos.pieces[US];
		const Bitboard* enemy = pos.pieces[!US];
		const AttackInfo& us = board.attacks[US];
		const AttackInfo& them = board.attacks[!US];

		//threats: undefended pieces always win something, defended ones only if the attacker is clearly cheaper
		const Bitboard undefended = us.by_officers & ~them.by_anyone;
		const Bitboard by_minors = us.by_type[KNIGHT] | us.by_type[BISHOP];
		put(row, ComponentId::THREATS_MVV_LVA,
			count(enemy[PAWN] & undefended), count(enemy[KNIGHT] & undefended), count(enemy[BISHOP] & undefended),
			count(enemy[ROOK] & undefended), count(enemy[QUEEN] & undefended),
			count(enemy[ROOK] & by_minors & them.by_anyone),
			count(enemy[QUEEN] & (by_minors | us.by_type[ROOK]) & them.by_anyone));

		const Bitboard pawn_attacks = us.by_type[PAWN];
		put(row, ComponentId::PAWN_HARASSMENT, count(enemy[KNIGHT] & pawn_attacks), count(enemy[BISHOP] & pawn_attacks),
			count(enemy[ROOK] & pawn_attacks), count(enemy[QUEEN] & pawn_attacks));

		//safe checks: squares from which a piece would check, not defended or only by the king while a second piece supports it
		const Bitboard supported = us.counter.atLeastTwo() | (us.counter.atLeastOne() & us.by_type[KING]);
		const Bitboard only_king_defends = them.by_type[KING] & ~them.counter.atLeastOne();
		const Bitboard safe = ~pos.color_occupancy[US] & (~them.by_anyone | (only_king_defends & supported));

		const Square enemy_king = ch::kingSquare(pos, !US);
		const Bitboard diagonals = getBishopAttacks(enemy_king, 0, pos.total_occupancy);
		const Bitboard lines = getRookAttacks(enemy_king, 0, pos.total_occupancy);
		const Bitboard check_squares[4] = { getKnightAttacks(enemy_king) & safe, diagonals & safe, lines & safe, (diagonals | lines) & safe };
		for (int type = KNIGHT; type <= QUEEN; ++type) {
			const Bitboard squares = check_squares[type - KNIGHT];
			int checks = 0;
			if (squares & us.by_type[type]) {
				Bitboard pieces = own[type];
				while (pieces) checks += count(board.attacks_from[BB::popLSB(pieces)] & squares);
			}
			putAt(row, ComponentId::SAFE_CHECKS, type - KNIGHT, checks);
		}

		//space: squares behind the pawn chains that the enemy doesn't attack
		const Bitboard behind = BB::rearSpan(US, ch::chainPawns(pos, US)) & ~ch::relative(US, BB::rankBB(0));
		put(row, ComponentId::BASE_CONTROL, count(behind & ~them.by_anyone));
	}


	//---------------------------------------------------------------- 3. pawn breaks and levers
	template <Color US>
	inline void pawnActionValues(const Board& board, Row& row) {
		const Position& pos = board.pos;
		const AttackInfo& us = board.attacks[US];
		const Bitboard empty = ~pos.total_occupancy;
		constexpr Bitboard THIRD_RANK = ch::relative(US, BB::rankBB(2));

		//all pushes at once. A supported pawn takes the defence of the rook behind it along
		const auto push = [&](Bitboard pawns) { return BB::forward(US, pawns) & empty; };
		const Bitboard single = push(pos.pieces[US][PAWN]), single_supported = push(us.pawns_with_support);
		const Bitboard twice = push(single & THIRD_RANK), twice_supported = push(single_supported & THIRD_RANK);
		const Bitboard defended = (single & (us.by_anyone | single_supported)) | (twice & (us.by_anyone | twice_supported));
		const Bitboard hits_pawn = getAllPawnAttacks(!US, pos.pieces[!US][PAWN]);	//from here a pawn attacks an enemy pawn
		put(row, ComponentId::PAWN_BREAKS, count(defended & hits_pawn));

		int levers = 0;
		const Bitboard targets = pos.pieces[!US][PAWN] & us.by_type[PAWN];
		if (targets) {	//here the kings count as attackers and defenders too
			SquareCounter attackers = us.counter, defenders = board.attacks[!US].counter;
			attackers.add(us.by_type[KING]);
			defenders.add(board.attacks[!US].by_type[KING]);
			levers = count(targets & attackers.greaterThan(defenders));
		}
		put(row, ComponentId::PAWN_LEVERS, levers);
	}


	//---------------------------------------------------------------- 3. knights, bishops, rooks
	template <Color US>
	inline void pieceValues(const Board& board, Row& row) {
		const Position& pos = board.pos;
		const Bitboard pawns = pos.pieces[US][PAWN], bishops = pos.pieces[US][BISHOP], rooks = pos.pieces[US][ROOK];
		const Bitboard enemy_bishops = pos.pieces[!US][BISHOP];

		put(row, ComponentId::KNIGHTS_ON_OUTPOSTS, count(pos.pieces[US][KNIGHT] & board.pawns[US].outposts));

		constexpr Bitboard FIANCHETTO = ch::relative(US, BB::oneSquareBB(ch::B2) | BB::oneSquareBB(ch::G2));
		put(row, ComponentId::FIANCHETTOED_BISHOPS, count(bishops & FIANCHETTO & BB::forward(!US, pawns)));

		const int light_bishops = count(bishops & BB::LIGHT_SQUARES), dark_bishops = count(bishops & ~BB::LIGHT_SQUARES);
		const int light_pawns = count(pawns & BB::LIGHT_SQUARES), dark_pawns = count(pawns & ~BB::LIGHT_SQUARES);
		put(row, ComponentId::GOOD_BAD_BISHOP, light_bishops * light_pawns + dark_bishops * dark_pawns,
			light_bishops * dark_pawns + dark_bishops * light_pawns);
		put(row, ComponentId::BISHOP_PAIR, light_bishops && dark_bishops);
		put(row, ComponentId::OPPOSITE_COLOR_BISHOPS, light_bishops + dark_bishops == 1 && count(enemy_bishops) == 1
			&& count((bishops | enemy_bishops) & BB::LIGHT_SQUARES) == 1);

		const Bitboard on_free_file = rooks & ~board.pawns[US].files;
		put(row, ComponentId::ROOK_ON_OPEN_FILE, count(on_free_file & ~board.pawns[!US].files));
		put(row, ComponentId::ROOK_ON_SEMI_OPEN_FILE, count(on_free_file & board.pawns[!US].files));

		constexpr Bitboard SEVENTH = ch::relative(US, BB::rankBB(6)), EIGHTH = ch::relative(US, BB::rankBB(7));
		const bool seventh_has_targets = (pos.pieces[!US][PAWN] & SEVENTH) || (pos.pieces[!US][KING] & EIGHTH);
		put(row, ComponentId::ROOK_ON_SEVENTH, seventh_has_targets ? count(rooks & SEVENTH) : 0);
		put(row, ComponentId::LIFTED_ROOK, count(rooks & ch::relative(US, BB::rankBB(2))));

		bool connected = false;
		Bitboard left = hasTwoOrMore(rooks) ? rooks : Bitboard{ 0 };
		while (left) {
			const Square sq = BB::popLSB(left);
			connected |= (board.attacks_from[sq] & rooks & BB::rankBB(BB::getRank(sq))) != 0;
		}
		put(row, ComponentId::CONNECTED_ROOKS, connected);
	}


	//---------------------------------------------------------------- 3. geometry
	struct LineCounts {
		int pins[3] = {};		//to a rook, queen, king
		int x_rays_own = 0, x_rays_enemy = 0;
	};

	//everything the slider on sq sees through exactly one piece: take away the first pieces it hits and look again
	template <Color US>
	inline void countLines(const Board& board, Square sq, Bitboard targets, Bitboard seen_through, LineCounts& counts) {
		const Position& pos = board.pos;
		const Bitboard* enemy = pos.pieces[!US];
		Bitboard hit = seen_through & ~board.attacks_from[sq] & targets;
		while (hit) {
			const Square target_sq = BB::popLSB(hit);
			const Bitboard target = BB::oneSquareBB(target_sq);
			const Bitboard blocker = getSquaresBetween(sq, target_sq) & pos.total_occupancy;

			const int target_type = target & enemy[KING] ? 2 : target & enemy[QUEEN] ? 1 : 0;
			Bitboard worth_as_much = enemy[KING];	//enemy pieces that are not cheaper than the target
			if (target_type <= 1) worth_as_much |= enemy[QUEEN];
			if (target_type == 0) worth_as_much |= enemy[ROOK];

			if (blocker & pos.color_occupancy[US]) ++counts.x_rays_own;
			else if (blocker & worth_as_much) ++counts.x_rays_enemy;
			else ++counts.pins[target_type];
		}
	}

	template <Color US>
	inline void lineValues(const Board& board, Row& row) {
		const Position& pos = board.pos;
		const Bitboard* own = pos.pieces[US];
		const Bitboard occupancy = pos.total_occupancy;
		//only targets worth more than the slider count
		const Bitboard for_queens = pos.pieces[!US][KING];
		const Bitboard for_rooks = for_queens | pos.pieces[!US][QUEEN];
		const Bitboard for_bishops = for_rooks | pos.pieces[!US][ROOK];

		LineCounts counts;
		const auto lookThrough = [&](Bitboard sliders, Bitboard targets, bool diagonal, bool straight) {
			while (sliders) {
				const Square sq = BB::popLSB(sliders);
				const Bitboard behind_something = targets & ~board.attacks_from[sq];
				const Bitboard occupancy_behind = occupancy & ~board.attacks_from[sq];
				//empty board first: most sliders don't point at a target at all
				if (diagonal && (getBishopAttacks(sq, 0, 0) & behind_something))
					countLines<US>(board, sq, targets, getBishopAttacks(sq, 0, occupancy_behind), counts);
				if (straight && (getRookAttacks(sq, 0, 0) & behind_something))
					countLines<US>(board, sq, targets, getRookAttacks(sq, 0, occupancy_behind), counts);
			}
		};
		lookThrough(own[BISHOP], for_bishops, true, false);
		lookThrough(own[ROOK], for_rooks, false, true);
		lookThrough(own[QUEEN], for_queens, true, true);
		put(row, ComponentId::PINS, counts.pins[0], counts.pins[1], counts.pins[2]);
		put(row, ComponentId::X_RAY_ATTACKS, counts.x_rays_own, counts.x_rays_enemy);
	}

	template <Color US>
	inline void diagonalAndBatteryValues(const Board& board, Row& row) {
		const Position& pos = board.pos;
		const Bitboard queens = pos.pieces[US][QUEEN];
		const Bitboard diagonal_pieces = pos.pieces[US][BISHOP] | queens, file_pieces = pos.pieces[US][ROOK] | queens;

		constexpr Bitboard A1_H8 = BB::oneSquareBB(ch::A1) | BB::getDiagonalMask(ch::A1);
		constexpr Bitboard H1_A8 = BB::oneSquareBB(ch::H1) | BB::getDiagonalMask(ch::H1);
		int long_bishops = 0, long_queens = 0;
		Bitboard left = diagonal_pieces & (A1_H8 | H1_A8);
		while (left) {
			const Square sq = BB::popLSB(left);
			const Bitboard piece = BB::oneSquareBB(sq);
			const Bitboard center = ch::CENTER & (piece & A1_H8 ? A1_H8 : H1_A8);
			if (center & ~(board.attacks_from[sq] | piece)) continue;	//doesn't see both center squares
			++(piece & queens ? long_queens : long_bishops);
		}
		put(row, ComponentId::LONG_DIAGONALS, long_bishops, long_queens);

		//batteries: popped pieces are gone, so every pair comes up once
		constexpr Bitboard DEEP = ch::relative(US, BB::rankBB(5) | BB::rankBB(6) | BB::rankBB(7));
		int on_files = 0, on_diagonals = 0;
		left = diagonal_pieces | file_pieces;
		while (left) {
			const Square a = BB::popLSB(left);
			const Bitboard piece = BB::oneSquareBB(a), attacks = board.attacks_from[a];
			if (!(attacks & left)) continue;

			const Bitboard file = BB::fileBB(BB::getFile(a));
			Bitboard partners = piece & file_pieces ? attacks & left & file & file_pieces : Bitboard{ 0 };
			while (partners) {
				const Bitboard both = attacks | board.attacks_from[BB::popLSB(partners)];
				on_files += (both & file & DEEP) != 0;
			}
			const Bitboard diagonals = getBishopAttacks(a, 0, 0);
			partners = piece & diagonal_pieces ? attacks & left & diagonals & diagonal_pieces : Bitboard{ 0 };
			while (partners) {
				const Square b = BB::popLSB(partners);
				on_diagonals += ((attacks | board.attacks_from[b]) & diagonals & getBishopAttacks(b, 0, 0) & DEEP) != 0;
			}
		}
		put(row, ComponentId::BATTERIES, on_files, on_diagonals);
	}


	//---------------------------------------------------------------- 3. material
	inline int material(const Position& pos, Color c) {
		int sum = 0;
		for (int type = PAWN; type <= QUEEN; ++type) sum += Evaluator::MATERIAL[type] * count(pos.pieces[c][type]);
		return sum;
	}

	template <Color US>
	inline void collectValues(const Board& board, Row& row) {
		kingValues<US>(board, row);
		passedPawnValues<US>(board, row);
		developmentValues<US>(board, row);
		initiativeValues<US>(board, row);
		pawnActionValues<US>(board, row);
		pieceValues<US>(board, row);
		lineValues<US>(board, row);
		diagonalAndBatteryValues<US>(board, row);
		put(row, ComponentId::QUEEN_ON_BOARD, board.pos.pieces[US][QUEEN] != 0);
	}
}//!namespace

void collectAllRawValues(const Position& pos, AllRawValues& result) {
	Row& white = result.sides[WHITE];
	Row& black = result.sides[BLACK];
	Board board(pos);

	//the order matters: attacks need the enemy's pawns, everything else needs the attacks of both sides
	analyzePawns<WHITE>(board, white);
	analyzePawns<BLACK>(board, black);
	collectAttacks<WHITE>(board, white);
	collectAttacks<BLACK>(board, black);
	collectValues<WHITE>(board, white);
	collectValues<BLACK>(board, black);

	const int white_material = material(pos, WHITE), black_material = material(pos, BLACK);
	const int lead = white_material - black_material, total = white_material + black_material;
	put(white, ComponentId::RELATIVE_LEAD, lead > 0 ? 1000 * lead / total : 0);
	put(black, ComponentId::RELATIVE_LEAD, lead < 0 ? 1000 * -lead / total : 0);
}
