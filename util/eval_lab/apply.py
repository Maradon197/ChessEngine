"""Puts the weights of fit.py into an engine: TunedWeights.hpp, and with pairs also PairTerms.hpp, Evaluator.cpp, CMakeLists.txt.

    python apply.py <folder that contains engine/> <weights.json>

build.py --patch does this in its private copy. Run it on the repo itself only when a version has won its matches.
"""

import json
import re
import sys
from pathlib import Path

from components import COUNTS, MAXIMUM, NAMES, OFFSETS, PAIR_INPUTS, parts

HERE = Path(__file__).resolve().parent


def number(value, digits=2):
    text = f"{value:.{digits}f}".rstrip("0")
    text += "0" if text.endswith(".") else ""
    return ("0.0" if text == "-0.0" else text) + "f"


def weight(pair, digits=2):
    return f"{{ {number(pair[0], digits)}, {number(pair[1], digits)} }}"


def read(path):
    with open(path, encoding="utf-8", newline="") as file:
        text = file.read()
    return text.replace("\r\n", "\n"), "\r\n" if "\r\n" in text else "\n"


def write(path, text, newline):
    with open(path, "w", encoding="utf-8", newline="") as file:
        file.write(text.replace("\n", newline))


def once(text, old, new):
    if text.count(old) != 1:
        raise SystemExit(f"the engine changed: can't find\n{old}\nAdjust apply.py")
    return text.replace(old, new)


def apply(folder, weights_path):
    data = json.loads(Path(weights_path).read_text())
    engine = Path(folder) / "engine"
    path = engine / "eval/TunedWeights.hpp"
    text, newline = read(path)

    text = re.sub(r"(TUNED_TEMPO = )-?[\d.]+f", lambda m: m[1] + number(data["tempo"]), text)
    before, rest = text.split("TUNED_MATERIAL = { {", 1)
    material, after = rest.split("\n} };", 1)
    values = iter(data["material"])
    material = re.sub(r"\{ -?[\d.]+f, -?[\d.]+f \}", lambda m: weight(next(values)), material)
    text = before + "TUNED_MATERIAL = { {" + material + "\n} };" + after

    def component(match):
        index = NAMES.index(match[1])
        own = data["raw_values"][OFFSETS[index]:OFFSETS[index] + COUNTS[index]]
        return f"\t{{ ComponentId::{match[1]}, {{ {{ {', '.join(weight(w) for w in own)} }} }} }},"
    text = re.sub(r"^\t\{ ComponentId::(\w+), \{ \{ .*$", component, text, flags=re.M)

    if data["pairs"]:
        used = [name for name in PAIR_INPUTS if any(name in (p["a"], p["b"]) for p in data["pairs"])]
        if "TUNED_PAIRS" in text:
            text = re.sub(r"(enum class PairInputId \{\n).*?(\};)", lambda m: m[1] + input_names(used) + m[2], text, flags=re.S)
            text = re.sub(r"(TUNED_PAIRS = std::to_array<TunedPair>\(\{\n).*?(\}\);)", lambda m: m[1] + pair_rows(data) + m[2], text, flags=re.S)
        else:
            text = add_pairs(engine, text, data, used)
        template, _ = read(HERE / "PairTerms.hpp.in")
        write(engine / "eval/PairTerms.hpp", once(template, "@INPUTS@", "".join(input_row(name) for name in used)), newline)
    elif "TUNED_PAIRS" in text:
        raise SystemExit("this engine has pairs, but the new weights were tuned without them")
    write(path, text, newline)


def pair_rows(data):
    return "".join(f"\t{{ PairType::{'VERSUS' if p['type'] == 'versus' else 'SAME_SIDE'}, PairInputId::{p['a']}, PairInputId::{p['b']}, "
                   f"{weight((p['middlegame'], p['endgame']), 3)} }},\n" for p in data["pairs"])


def input_names(used):
    return "".join(f"\t{name},\n" for name in used)


def input_row(name):
    columns = [f"{{ ComponentId::{component}, {{ {', '.join(map(str, values))} }} }}" for component, values in parts(name).items()]
    maximum = f", {MAXIMUM[name]}" if name in MAXIMUM else ""
    return f"\t\t{{ PairInputId::{name}, {{ {{ {', '.join(columns)} }} }}{maximum} }},\n"


def add_pairs(engine, text, data, used):
    """The first time: declares TunedPair and connects PairTerms.hpp."""
    text = once(text, "constexpr float TUNED_TEMPO", """//What the pairs are made of, see PairTerms.hpp
enum class PairInputId {
""" + input_names(used) + """};

//two of them working together
enum class PairType { SAME_SIDE, VERSUS };
struct TunedPair {
	PairType type = PairType::SAME_SIDE;
	PairInputId a{};
	PairInputId b{};
	TunedWeight weight;
};

constexpr float TUNED_TEMPO""")
    text = once(text, "\n#endif //!INCLUDED", "\n//What two values are worth together, on top of their own weights above. Strongest first\nconstexpr auto TUNED_PAIRS = std::to_array<TunedPair>({\n" + pair_rows(data) + "});\n\n#endif //!INCLUDED")

    path = engine / "eval/Evaluator.cpp"
    code, newline = read(path)
    code = once(code, '#include "TunedWeights.hpp"\n', '#include "TunedWeights.hpp"\n#include "PairTerms.hpp"\n')
    row = "		endgame += difference * WEIGHT_ROWS.endgame[i];\n	}\n"
    code = once(code, row, row + "	pairs::addAll(own_values, enemy_values, middlegame, endgame);\n")
    write(path, code, newline)

    path = engine / "CMakeLists.txt"
    lists, newline = read(path)
    write(path, once(lists, "    eval/TunedWeights.hpp\n", "    eval/TunedWeights.hpp\n    eval/PairTerms.hpp\n"), newline)
    return text


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    apply(sys.argv[1], sys.argv[2])
