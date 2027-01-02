"""Copies core, engine and util/notation into a private folder, inserts the lab hooks there and compiles lab.cpp.

    python util/eval_lab/build.py <folder> [--patch pairs.json]

--patch: also puts the weights and pairs of fit.py into that copy (see apply.py), so "-" in lab means the new evaluation.
Needs g++ 11 or newer (Linux, WSL). The repo itself is never changed.
"""

import argparse
import shutil
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import apply

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]


def insert(path, anchor, text):
    code = path.read_text(encoding="utf-8")
    if code.count(anchor) != 1:
        raise SystemExit(f"{path.name} changed: can't find '{anchor}'. Adjust build.py")
    path.write_text(code.replace(anchor, text), encoding="utf-8")


parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
parser.add_argument("folder", type=Path)
parser.add_argument("--patch", type=Path)
args = parser.parse_args()

copy = args.folder.resolve() / "source"
if copy.is_relative_to(REPO):
    raise SystemExit("use a folder outside of the repo")
if copy.exists():
    shutil.rmtree(copy)
for part in ("core", "engine", "util/notation"):
    shutil.copytree(REPO / part, copy / part, ignore=shutil.ignore_patterns("out", "build", ".vs", "CMakeFiles"))
for name in ("lab.hpp", "lab.cpp"):
    shutil.copy(HERE / name, copy)

if args.patch:
    apply.apply(copy, args.patch)

evaluate = "EvalValue Evaluator::overallScore(const Position& pos) {"
insert(copy / "engine/eval/Evaluator.cpp", evaluate, f"""#include "lab.hpp"
thread_local const LabWeights* LAB_WEIGHTS = nullptr;
thread_local void (*LAB_ON_EVAL)(const Position&) = nullptr;
{evaluate}
	if (LAB_WEIGHTS) return LAB_WEIGHTS->score(pos);""")
quiescence = "EvalValue Searcher::quiescenceRecursiveSearch(SearchInfo node) {"
insert(copy / "engine/search/Searcher.cpp", quiescence, f"""extern thread_local void (*LAB_ON_EVAL)(const Position&);
{quiescence}
	if (LAB_ON_EVAL) LAB_ON_EVAL(board.getPosition());""")
table = "TranspositionTable::TranspositionTable(std::size_t size_mb) {"
insert(copy / "engine/search/TranspositionTable.cpp", table, f"""thread_local std::size_t LAB_TT_MB = 0;
{table}
	if (LAB_TT_MB) size_mb = LAB_TT_MB;""")

sources = [p for p in sorted((copy / "core").rglob("*.cpp")) if p.name != "IOHandler.cpp"]
sources += sorted((copy / "engine/eval").glob("*.cpp")) + sorted((copy / "engine/eval/components").glob("*.cpp"))
sources += [copy / "engine/search/Searcher.cpp", copy / "engine/search/TranspositionTable.cpp", copy / "util/notation/Fen.cpp", copy / "lab.cpp"]
folders = {copy} | {p.parent for p in copy.rglob("*.hpp")}
flags = ["g++", "-std=c++20", "-O3", "-march=native", "-flto=auto", "-DNDEBUG"]
flags += [x for h in ("cstring", "atomic", "string", "mutex", "array") for x in ("-include", h)] + [f"-I{f}" for f in sorted(folders)]
objects = copy / "obj"
objects.mkdir()


def compile_file(source):
    target = objects / (source.stem + ".o")
    subprocess.run(flags + ["-c", str(source), "-o", str(target)], check=True)
    return str(target)


with ThreadPoolExecutor(4) as pool:
    compiled = list(pool.map(compile_file, sources))
program = args.folder.resolve() / "lab"
subprocess.run(flags + compiled + ["-o", str(program), "-lpthread"], check=True)
print(program)
