"""Finds sibling positions: nearly the same component values and material, but very different labels.
What separates two siblings is something the components don't tell.

    python find_siblings.py siblings.csv
    python find_siblings.py siblings.csv --max-distance 0       only identical vectors

Reads database/large (see database/README.md). Needs: pip install numpy faiss-cpu.
The whole large set takes a while (about half an hour on two cores), --sample 1000000 is much faster.
"""

import argparse
import csv
from pathlib import Path

import faiss
import numpy as np

DATABASE = Path(__file__).resolve().parents[2] / "database" / "large"
LABEL_SCALE = 0.6       # the labels are from 2020, x 0.6 matches Stockfish 16's centipawns


def win_expectancy(centipawns):
    return 100 / (1 + np.exp(-0.00368 * np.asarray(centipawns, dtype=float)))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("output", help="CSV file to write")
    parser.add_argument("--database", type=Path, default=DATABASE)
    parser.add_argument("--max-distance", type=float, default=16,
                        help="squared distance, every value scaled by its usual spread (default 16)")
    parser.add_argument("--min-gap", type=float, default=15, help="label gap in points of win expectancy (default 15)")
    parser.add_argument("--max-rhea-gap", type=float, default=4, help="the same for Rhea's static eval (default 4)")
    parser.add_argument("--min-move", type=int, default=9, help="skip earlier moves (default 9)")
    parser.add_argument("--neighbours", type=int, default=16, help="closest positions to compare with (default 16)")
    parser.add_argument("--sample", type=int, help="use only this many random positions")
    args = parser.parse_args()

    values = np.load(args.database / "raw_values.npy", mmap_mode="r")
    material = np.load(args.database / "material.npy")
    label = win_expectancy(np.load(args.database / "label.npy") * LABEL_SCALE)
    static = np.load(args.database / "rhea_static.npy")
    rhea = win_expectancy(static)
    game = np.load(args.database / "game.npy")
    fens = (args.database / "fens.txt").read_bytes().splitlines()

    random = np.random.default_rng(1)
    rows = np.arange(len(label))
    if args.sample and args.sample < len(rows):
        rows = np.sort(random.choice(rows, args.sample, replace=False))
    rows = rows[[int(fens[row].rsplit(b" ", 1)[1]) >= args.min_move for row in rows]]

    # both sides share one scale, rare values don't get an extreme weight
    sample = np.asarray(values[np.sort(random.choice(len(values), min(200_000, len(values)), replace=False))], np.float32)
    half = values.shape[1] // 2
    spread = np.maximum((sample[:, :half].std(0) + sample[:, half:].std(0)) / 2, 0.15)
    spread = np.concatenate([spread, spread])

    # only positions with the same material are compared
    _, group = np.unique(material[rows], axis=0, return_inverse=True)
    group = group.ravel()
    order = np.argsort(group, kind="stable")
    groups = np.split(rows[order], np.flatnonzero(np.diff(group[order])) + 1)
    groups.sort(key=len, reverse=True)
    print(f"{len(rows)} positions, {len(groups)} different material balances", flush=True)

    pairs = {}
    done = 0
    for members in groups:
        done += len(members)
        if len(members) < 2:
            continue
        vectors = np.ascontiguousarray(values[members] / spread, dtype=np.float32)
        index = faiss.IndexFlatL2(vectors.shape[1])
        index.add(vectors)
        distances, neighbours = index.search(vectors, min(args.neighbours, len(members)))
        a = np.repeat(members, distances.shape[1])
        b = members[neighbours.ravel()]
        distance = distances.ravel()
        # the better one becomes a: a pair found from both sides is stored once
        worse = label[a] < label[b]
        a, b = np.where(worse, b, a), np.where(worse, a, b)
        hit = ((label[a] - label[b] >= args.min_gap) & (distance <= args.max_distance + 1e-3)
               & (np.abs(rhea[a] - rhea[b]) <= args.max_rhea_gap))
        pairs.update(zip(zip(a[hit].tolist(), b[hit].tolist()), distance[hit].tolist()))
        if len(members) > 20_000:
            print(f"{done} positions done, {len(pairs)} pairs", flush=True)

    with open(args.output, "w", newline="", encoding="utf-8") as file:
        writer = csv.writer(file)
        writer.writerow(["fen_a", "fen_b", "label_gap", "rhea_static_a", "rhea_static_b",
                         "distance", "differing_values", "same_game"])
        for (a, b), distance in sorted(pairs.items(), key=lambda item: item[1] - (label[item[0][0]] - label[item[0][1]])):
            writer.writerow([fens[a].decode(), fens[b].decode(), f"{label[a] - label[b]:.1f}", static[a], static[b],
                             f"{distance:.2f}", int(np.count_nonzero(values[a] != values[b])), int(game[a] == game[b])])
    print(f"{len(pairs)} pairs written to {args.output}")


if __name__ == "__main__":
    main()
