#include "MagicBitboards.hpp"

#include <cstddef>

#include "DataTypes.hpp"
#include "Bitboard.hpp"

namespace {
	//found by trial and error: random numbers until no two different attacks share an index
	constexpr Bitboard BISHOP_MAGIC[64] = {
		0x0004641000410100ULL, 0x041041A801024062ULL, 0x0088880040808044ULL, 0x0408204040200000ULL,
		0x0541104012040000ULL, 0x2081012010000C00ULL, 0x00008C040A4269C0ULL, 0x9022821041200800ULL,
		0x008620481020E080ULL, 0x81201001020C0041ULL, 0x0008704440404000ULL, 0x0000041042000001ULL,
		0x4001011040000000ULL, 0x4600020804040200ULL, 0x0118040241100802ULL, 0x8410050110900508ULL,
		0x04114956200A0400ULL, 0x8010008902408400ULL, 0x0008043004282020ULL, 0x0D12448401020010ULL,
		0x4108800406A00000ULL, 0x680A001040422008ULL, 0x025040240A0E9000ULL, 0x400104160100A200ULL,
		0x8402400010440861ULL, 0xF0821082081008A0ULL, 0x2003044830004200ULL, 0x0800802002020200ULL,
		0x0182040022008200ULL, 0x41D0050000240110ULL, 0x0008044081340202ULL, 0x00022A8002008092ULL,
		0x0C30101040840486ULL, 0x00C8061100288108ULL, 0x5846002402820800ULL, 0x0020040400080210ULL,
		0x0000540400004100ULL, 0x0010060090020050ULL, 0x0032088101420808ULL, 0x0A0121042A420200ULL,
		0x0162080240200820ULL, 0xA004880422001000ULL, 0x0084104030040809ULL, 0x04013442008C6800ULL,
		0x0180105202001090ULL, 0x0040008106100102ULL, 0x4004080810462104ULL, 0x0230140090828420ULL,
		0x0400A22820040021ULL, 0x9001A9030820C000ULL, 0x0090652209106100ULL, 0x0900148020881108ULL,
		0xA045085002021000ULL, 0x4488A00410088800ULL, 0x00524208180080C0ULL, 0x0D20A42902082596ULL,
		0x0C8015040120180CULL, 0x0800060494144201ULL, 0x060000384044100AULL, 0x7020340000840402ULL,
		0xC244040020A04121ULL, 0x00010040320C0442ULL, 0x8010C024C8122840ULL, 0x102410100043014AULL };
	constexpr Bitboard ROOK_MAGIC[64] = {
		0x1080001A84400020ULL, 0x0040200040001000ULL, 0x2900102000400D00ULL, 0x0480041000080080ULL,
		0x0200042008100200ULL, 0x8100020801000400ULL, 0x0C00020400885001ULL, 0x4080004AA0800100ULL,
		0x0001002041008002ULL, 0x0200802000804000ULL, 0x2000808010002000ULL, 0x0080800800100081ULL,
		0x0001000800100500ULL, 0x4008802400320080ULL, 0x25C1000100040200ULL, 0x0013001681610002ULL,
		0x0040008000408020ULL, 0x0201010020804000ULL, 0x0045888010012004ULL, 0x8400848008001000ULL,
		0x8106020004201008ULL, 0x4E2A808004000200ULL, 0x0080040090020801ULL, 0x0080020000410084ULL,
		0x0000802080004012ULL, 0x0000200040005000ULL, 0x2000200180300085ULL, 0x0840080080801000ULL,
		0x0202080100050010ULL, 0x1002000200094490ULL, 0x9402080400021001ULL, 0x0841000100205082ULL,
		0x1026400094800020ULL, 0x0210002000400048ULL, 0x0441001143002000ULL, 0x0100801000800800ULL,
		0x1008020040400400ULL, 0x8289000229004400ULL, 0x0290011004000208ULL, 0x211004059A000041ULL,
		0x1200902040008000ULL, 0x0200201000404000ULL, 0x2081001020010043ULL, 0x8008400812020020ULL,
		0x4004000408008080ULL, 0x8182000810020004ULL, 0x1005002A0009000CULL, 0x0918007081020004ULL,
		0xA220520108802200ULL, 0xC440102484450100ULL, 0x4340450020001100ULL, 0x0020100300200900ULL,
		0x1000802400080180ULL, 0x8400800400020080ULL, 0x4102010802100400ULL, 0x1001000200A04100ULL,
		0x0120402100108009ULL, 0x0420208100104001ULL, 0x8010092000410013ULL, 0x0086009020400886ULL,
		0x090E000820104C26ULL, 0x028D000204000801ULL, 0x0808304088090214ULL, 0x40C1010884240042ULL };

	struct Magic {
		Bitboard mask = 0;	//squares where a blocker matters. Not the edge: the ray ends there anyway
		Bitboard magic = 0;
		int shift = 0;
		Bitboard* attacks = nullptr;	//this square's part of the table

		std::size_t getIndex(Bitboard occupancy) const {
			return static_cast<std::size_t>(((occupancy & mask) * magic) >> shift);
		}
	};

	Magic bishop_magics[64];
	Magic rook_magics[64];

	//sizes: sum of 2^(squares in mask) over all 64 squares
	Bitboard bishop_attacks[5248];
	Bitboard rook_attacks[102400];

	constexpr int BISHOP_DIRECTIONS[4][2] = { { 1, 1 }, { -1, 1 }, { 1, -1 }, { -1, -1 } };	//file, rank
	constexpr int ROOK_DIRECTIONS[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };

	//walks every ray up to and including the first blocker. Slow, only used to fill the tables
	Bitboard walkRays(Square sq, Bitboard occupancy, const int (&directions)[4][2]) {
		Bitboard attacks = 0;
		for (const auto& direction : directions) {
			int file = BB::getFile(sq) + direction[0];
			int rank = BB::getRank(sq) + direction[1];
			while (file >= 0 && file < 8 && rank >= 0 && rank < 8) {
				const Bitboard target = BB::oneSquareBB(static_cast<Square>(rank * 8 + file));
				attacks |= target;
				if (occupancy & target) break;
				file += direction[0];
				rank += direction[1];
			}
		}
		return attacks;
	}

	//board edges the piece doesn't stand on itself
	Bitboard getIrrelevantEdges(Square sq) {
		const Bitboard files = (BB::fileBB(0) | BB::fileBB(7)) & ~BB::fileBB(BB::getFile(sq));
		const Bitboard ranks = (BB::rankBB(0) | BB::rankBB(7)) & ~BB::rankBB(BB::getRank(sq));
		return files | ranks;
	}

	void initMagics(Magic (&magics)[64], const Bitboard (&numbers)[64], Bitboard* table, const int (&directions)[4][2]) {
		for (Square sq = 0; sq < 64; ++sq) {
			Magic& entry = magics[sq];
			entry.mask = walkRays(sq, 0, directions) & ~getIrrelevantEdges(sq);
			entry.magic = numbers[sq];
			entry.shift = 64 - BB::popCount(entry.mask);
			entry.attacks = table;

			//all combinations of blockers on the mask, ends when it is back at 0
			Bitboard blockers = 0;
			do {
				entry.attacks[entry.getIndex(blockers)] = walkRays(sq, blockers, directions);
				blockers = (blockers - entry.mask) & entry.mask;
				++table;	//next square starts behind this one
			} while (blockers);
		}
	}
}

void initMagicBitboards() {
	initMagics(bishop_magics, BISHOP_MAGIC, bishop_attacks, BISHOP_DIRECTIONS);
	initMagics(rook_magics, ROOK_MAGIC, rook_attacks, ROOK_DIRECTIONS);
}

Bitboard getBishopAttacksMagic(Square sq, Bitboard own_occupancy, Bitboard enemy_occupancy) {
	const Magic& entry = bishop_magics[sq];
	return entry.attacks[entry.getIndex(own_occupancy | enemy_occupancy)] & ~own_occupancy;
}

Bitboard getRookAttacksMagic(Square sq, Bitboard own_occupancy, Bitboard enemy_occupancy) {
	const Magic& entry = rook_magics[sq];
	return entry.attacks[entry.getIndex(own_occupancy | enemy_occupancy)] & ~own_occupancy;
}
