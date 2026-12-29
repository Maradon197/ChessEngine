"""Python access to rhea_cli. The other tools import this."""

import json
import re
import subprocess
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]


def find_cli():
    """The newest rhea_cli in any build folder of the repo."""
    found = [p for folder in ("build", "out") if (REPO / folder).is_dir()
             for p in (REPO / folder).rglob("rhea_cli*") if p.name in ("rhea_cli", "rhea_cli.exe") and p.is_file()]
    if not found:
        raise SystemExit("rhea_cli not found: build it first (cmake target rhea_cli) or pass --rhea <path>")
    return max(found, key=lambda p: p.stat().st_mtime)


def run(fens, depth=0, raw=False, cli=None):
    """One dict per FEN: static, search, move, own, enemy. Centipawns, side to move's view."""
    command = [str(cli or find_cli()), "--depth", str(depth)] + (["--raw"] if raw else [])
    result = subprocess.run(command, input="\n".join(fens) + "\n", capture_output=True, text=True)
    lines = result.stdout.splitlines()
    if len(lines) != len(fens):
        raise RuntimeError(f"rhea_cli gave {len(lines)} lines for {len(fens)} FENs. {result.stderr}")
    return [json.loads(line) for line in lines]


def value_names():
    """Names of one side's raw values, e.g. KING_LUFT[0], read from the engine's headers."""
    def code(path):
        return re.sub(r"//.*", "", (REPO / path).read_text(encoding="utf-8"))

    enum = re.search(r"enum class ComponentId[^{]*{(.*?)}", code("engine/EngineTypes.hpp"), re.S)[1]
    ids = [name for name in re.findall(r"\w+", enum) if name != "COUNT"]
    counts = re.search(r"RAW_VALUE_COUNTS = {(.*?)}", code("engine/eval/components/AllRawValues.hpp"), re.S)[1]
    counts = [int(count) for count in re.findall(r"\d+", counts)]
    if len(ids) != len(counts):
        raise RuntimeError("ComponentId and RAW_VALUE_COUNTS don't match, or their layout changed")
    return [f"{name}[{i}]" for name, count in zip(ids, counts) for i in range(count)]


def changed_values(before, after):
    """What differs between two results of run(..., raw=True)."""
    names = value_names()
    return [f"{side} {name} {x}->{y}" for side in ("own", "enemy")
            for name, x, y in zip(names, before[side], after[side]) if x != y]
