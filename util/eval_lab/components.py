"""Component names, their places in the raw values, and the one number per component that pairs use."""

import re
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]


def _code(path):
    return re.sub(r"//.*", "", (REPO / path).read_text(encoding="utf-8"))


NAMES = [n for n in re.findall(r"\w+", re.search(r"enum class ComponentId[^{]*{(.*?)}", _code("engine/EngineTypes.hpp"), re.S)[1]) if n != "COUNT"]
COUNTS = [int(c) for c in re.findall(r"\d+", re.search(r"RAW_VALUE_COUNTS = {(.*?)}", _code("engine/eval/components/AllRawValues.hpp"), re.S)[1])]
if len(NAMES) != len(COUNTS):
    raise SystemExit("ComponentId and RAW_VALUE_COUNTS don't match, or their layout changed")
OFFSETS = [sum(COUNTS[:i]) for i in range(len(COUNTS) + 1)]
VALUES_PER_SIDE = OFFSETS[-1]

# A pair multiplies ONE number per component: its raw values times these factors, added up. Not listed: all factors 1
FACTORS = {
    "PAWNS_IN_FRONT_OF_KING": [2, 1],               # directly in front counts twice
    "KING_CAN_CASTLE": [1, 1, 0, 0],                # rights only
    "KING_ATTACKERS": [1, 0],                       # attacked squares, without the size of the ring
    "ATTACKER_DISTANCE": [4, 3, 2, 1],              # closer = more
    "ATTACKER_COORDINATION": [1, 2],
    "PAWN_STORM_STRENGTH": [1, 2, 3, 4],            # further = more
    "KING_PAWN_PROXIMITY": [3, 2, 1, 3, 2, 1],      # closer = more, pawns of both colors
    "QUEEN_EXPOSURE": [1, 0],
    "PASSED_PAWNS": [1, 0],                         # without the connected bonus
    "PASSED_PAWN_ADVANCEMENT": [0, 0, 1, 2, 4, 6],
    "KNIGHT_MOBILITY": [0, 1, 0],                   # only the number of squares
    "BISHOP_MOBILITY": [0, 1, 0],
    "ROOK_MOBILITY": [0, 1, 0],
    "GOOD_BAD_BISHOP": [1, 0],                      # own pawns on the bishop's color
}
MAXIMUM = {"SAFE_CHECKS": 6, "KING_CAN_CASTLE": 1, "ALL_THREATS": 5}
# Several components as one number, only used when a pair file names them (--select tries single components)
BUNDLES = {
    "FILES_AT_KING": {"OPEN_FILES_AT_KING": [2, 2], "SEMI_OPEN_FILES_AT_KING": [1, 1]},
    "MINOR_MOBILITY": {"KNIGHT_MOBILITY": [0, 1, 0], "BISHOP_MOBILITY": [0, 1, 0]},
    "ALL_THREATS": {"THREATS_MVV_LVA": [1] * 7, "PAWN_HARASSMENT": [1] * 4},
}
NO_PAIRS = {"RELATIVE_LEAD"}                        # material, not a positional component


def parts(name):
    """{component: factors} of a pair input."""
    return BUNDLES.get(name) or {name: FACTORS.get(name, [1] * COUNTS[NAMES.index(name)])}


SINGLE_INPUTS = [n for n in NAMES if n not in NO_PAIRS]
PAIR_INPUTS = SINGLE_INPUTS + list(BUNDLES)
