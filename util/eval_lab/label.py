"""Labels positions with Stockfish. Can be stopped and continued: run the same command again.

    python label.py <in> <out> --stockfish <path> [--nodes 4000] [--seconds N]

in: "game <tab> FEN" per line. out.0, out.1, ...: "game <tab> FEN <tab> centipawns, side to move's view"
Skipped: mates, more than 25 pawns, and positions whose best move is a capture or promotion (not quiet).
Afterwards: cat out.[0-9]* > labelled.txt
"""

import argparse
import os
import subprocess
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path


def is_occupied(fen, square):
    column = 0
    for piece in fen.split()[0].split("/")[8 - int(square[1])]:
        if piece.isdigit():
            column += int(piece)
            continue
        if column == ord(square[0]) - ord("a"):
            return True
        column += 1
    return False


def work(args, worker, workers, start):
    progress = Path(f"{args.out}.progress{worker}")
    done = int(progress.read_text()) if progress.exists() else 0
    engine = subprocess.Popen([args.stockfish], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1)
    engine.stdin.write("setoption name Hash value 16\nisready\n")
    while engine.stdout.readline().strip() != "readyok":
        pass

    seen = kept = 0
    with open(args.input) as lines, open(f"{args.out}.{worker}", "a") as out:
        for index, line in enumerate(lines):
            if index % workers != worker:
                continue
            if seen < done:
                seen += 1
                continue
            if args.seconds and time.time() - start > args.seconds:
                break
            seen += 1
            game, fen = line.rstrip("\n").split("\t")
            engine.stdin.write(f"position fen {fen}\ngo nodes {args.nodes}\n")
            score = None
            while True:
                words = engine.stdout.readline().split()
                if words and words[0] == "bestmove":
                    best = words[1]
                    break
                if "score" in words and "lowerbound" not in words and "upperbound" not in words:
                    at = words.index("score")
                    score = int(words[at + 2]) if words[at + 1] == "cp" else None
            if best == "(none)" or len(best) == 5 or score is None or abs(score) > 2500 or is_occupied(fen, best[2:4]):
                continue
            out.write(f"{game}\t{fen}\t{score}\n")
            kept += 1
    progress.write_text(str(seen))
    engine.stdin.write("quit\n")
    engine.wait()
    return seen, kept


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("input")
    parser.add_argument("out")
    parser.add_argument("--stockfish", default="stockfish")
    parser.add_argument("--nodes", type=int, default=4000)
    parser.add_argument("--seconds", type=float)
    parser.add_argument("--workers", type=int, default=os.cpu_count())  # keep it the same when continuing
    options = parser.parse_args()
    begin = time.time()
    with ThreadPoolExecutor(options.workers) as pool:
        results = list(pool.map(lambda w: work(options, w, options.workers, begin), range(options.workers)))
    print(f"{sum(r[0] for r in results)} read, {sum(r[1] for r in results)} kept")
