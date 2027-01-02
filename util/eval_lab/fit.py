"""Texel-tunes tempo, material and all components, optionally with component pairs.

    python fit.py <data...> --out refit                                 no pairs
    python fit.py <data...> --out best30 --select 30                    picks the 30 pairs that lower the error most
    python fit.py <data...> --out mine --pairs my_pairs.txt             given pairs

data: files of "lab extract" without their ending. Writes out.json (for apply.py / build.py --patch) and, without
pairs, out.weights (for lab match). Pair files: one pair per line, # starts a comment,
names as in ComponentId or one of the BUNDLES in components.py
    same   KING_ATTACKERS QUEEN_ON_BOARD            my A * my B    - their A * their B
    versus ATTACKER_DISTANCE PAWNS_IN_FRONT_OF_KING my A * their B - their A * my B

Error = mean |win expectancy difference| in points on held-out games. Less error is NOT automatically more Elo: always
play matches. --select tries all pairs of all components: about 6 minutes for 630,000 positions on 4 threads, 2.5 GB RAM.
"""

import argparse
import json
import re

import numpy as np

from components import COUNTS, MAXIMUM, NAMES, OFFSETS, PAIR_INPUTS as PAIR_NAMES, REPO, SINGLE_INPUTS, VALUES_PER_SIDE as S, parts

K = 0.00368                     # win expectancy = 1 / (1 + exp(-K * centipawns))
BASE = 11 + 2 * S               # tempo, material mg + eg, raw values mg + eg
NUMBERS = r"\{ (-?[\d.]+)f, (-?[\d.]+)f \}"


def current_weights():
    """TunedWeights.hpp as one vector, and which raw values are tuned at all."""
    code = (REPO / "engine/eval/TunedWeights.hpp").read_text(encoding="utf-8")
    weights, tuned = np.zeros(BASE), np.zeros(S, bool)
    weights[0] = float(re.search(r"TUNED_TEMPO = (-?[\d.]+)", code)[1])
    material = re.search(r"TUNED_MATERIAL = (.*?)\n\} \};", code, re.S)[1]
    for i, (mg, eg) in enumerate(re.findall(NUMBERS, material)):
        weights[1 + i], weights[6 + i] = float(mg), float(eg)
    for name, line in re.findall(r"^\t\{ ComponentId::(\w+), (\{ \{ .*)$", code, re.M):
        for i, (mg, eg) in enumerate(re.findall(NUMBERS, line)):
            slot = OFFSETS[NAMES.index(name)] + i
            weights[11 + slot], weights[11 + S + slot], tuned[slot] = float(mg), float(eg), True
    return weights, tuned


class Data:
    def __init__(self, paths):
        rows = np.concatenate([np.fromfile(p + ".bin", np.int16).reshape(-1, 2 * S + 12) for p in paths])
        self.game = np.concatenate([np.fromfile(p + ".game", np.int32) for p in paths])
        self.own, self.enemy = rows[:, :S], rows[:, S:2 * S]
        self.own_material, self.enemy_material = rows[:, 2 * S:2 * S + 5], rows[:, 2 * S + 5:2 * S + 10]
        self.target = expectancy(rows[:, -2].astype(np.float32))
        pieces = (self.own_material + self.enemy_material) @ np.array([0, 1, 1, 2, 4])
        self.phase = np.minimum(24, pieces).astype(np.float32) / 24
        held_out = (self.game.astype(np.int64) * 2654435761 % 2**32) % 100 < 12     # whole games, never single positions
        self.train, self.test = np.flatnonzero(~held_out), np.flatnonzero(held_out)


def expectancy(centipawns):
    return 1 / (1 + np.exp(-K * centipawns))


PAIR_MATRIX = np.zeros((len(PAIR_NAMES), S), np.float32)
for row, name in zip(PAIR_MATRIX, PAIR_NAMES):
    for component, component_factors in parts(name).items():
        first = OFFSETS[NAMES.index(component)]
        row[first:first + COUNTS[NAMES.index(component)]] = component_factors
PAIR_MAXIMUM = np.array([MAXIMUM.get(n, 1000) for n in PAIR_NAMES], np.float32)


def pair_values(data, index, pairs):
    own = np.minimum(data.own[index].astype(np.float32) @ PAIR_MATRIX.T, PAIR_MAXIMUM)
    enemy = np.minimum(data.enemy[index].astype(np.float32) @ PAIR_MATRIX.T, PAIR_MAXIMUM)
    versus, a, b = (np.array(column) for column in zip(*pairs))
    versus = versus.astype(bool)
    return own[:, a] * np.where(versus, enemy[:, b], own[:, b]) - enemy[:, a] * np.where(versus, own[:, b], enemy[:, b])


def features(data, index, pairs):
    """Every column times its weight, added up = centipawns. Each value comes twice: for the middlegame and the endgame."""
    phase = data.phase[index][:, None]
    columns = [np.ones((len(index), 1), np.float32)]
    parts = [data.own_material[index] - data.enemy_material[index], data.own[index] - data.enemy[index]]
    parts = [p.astype(np.float32) for p in parts] + ([pair_values(data, index, pairs)] if pairs else [])
    for part in parts:
        columns += [part * phase, part * (1 - phase)]
    return np.concatenate(columns, 1)


def chunks(index, size=40000):
    return np.array_split(index, max(1, len(index) // size))


def fit(data, start, tuned, pairs, regularisation=1.5e-6, steps=5):
    """Gauss-Newton on the squared error of the win expectancy. Very weakly pulled towards the start weights."""
    size = BASE + 2 * len(pairs)
    weights = np.zeros(size)
    weights[:BASE] = start
    origin = weights.copy()
    fixed = np.zeros(size, bool)
    fixed[11:11 + S] = fixed[11 + S:BASE] = ~tuned
    for step in range(steps):
        curvature, gradient, squares = np.zeros((size, size)), np.zeros(size), np.zeros(size)
        for index in chunks(data.train):
            x = features(data, index, pairs)
            p = expectancy(x @ weights.astype(np.float32))
            if step == 0:
                squares += (x.astype(np.float64) ** 2).sum(0)
            x *= (K * p * (1 - p))[:, None]
            curvature += x.T @ x
            gradient += x.T @ (p - data.target[index])
        if step == 0:
            pull = regularisation * squares * K * K
            free = ~fixed & (squares / len(data.train) > 1e-6)
        weights[free] -= np.linalg.solve((curvature + np.diag(pull))[np.ix_(free, free)], (gradient + pull * (weights - origin))[free])
    return weights


def select(data, weights, count):
    """Greedy: always adds the pair that lowers the (linearised) training error most, given the ones already in."""
    n = len(SINGLE_INPUTS)
    pairs = [(0, a, b) for a in range(n) for b in range(a, n)] + [(1, a, b) for a in range(n) for b in range(a + 1, n)]
    total = len(pairs)
    size = BASE + 2 * total
    curvature, gradient = np.zeros((size, size), np.float32), np.zeros(size)
    parts = chunks(data.train, 10000)
    for number, index in enumerate(parts):
        x = features(data, index, pairs)
        p = expectancy(x[:, :BASE] @ weights.astype(np.float32))
        x *= (K * p * (1 - p))[:, None]
        gradient += x.T @ (data.target[index] - p)
        curvature += x.T @ x
        print(f"\rlooking at {total} pairs: {100 * (number + 1) // len(parts)}%", end="", flush=True)
    print()

    # what the single weights can't explain on their own
    diagonal = curvature.diagonal().astype(np.float64)
    base = np.flatnonzero(diagonal[:BASE] > 1e-9)
    inverse = np.linalg.inv(curvature[np.ix_(base, base)].astype(np.float64) + np.diag(diagonal[base] * 1e-5 + 1e-12))
    cross = curvature[BASE:][:, base].astype(np.float64)
    rest = curvature[BASE:, BASE:].copy()
    del curvature
    rest -= ((cross @ inverse) @ cross.T).astype(np.float32)
    gradient = gradient[BASE:] - cross @ (inverse @ gradient[base])
    diagonal = diagonal[BASE:]
    every = np.arange(2 * total)
    rest[every, every] += (diagonal * 1e-3 + 1e-6).astype(np.float32)
    impossible = (diagonal[:total] < 1e-3) | (diagonal[total:] < 1e-3)     # hardly ever different from 0

    chosen, mg, eg = [], np.arange(total), np.arange(total) + total
    for _ in range(count):
        a, b, c = (rest[i, j].astype(np.float64) for i, j in ((mg, mg), (mg, eg), (eg, eg)))
        determinant = a * c - b * b
        gain = (c * gradient[mg] ** 2 - 2 * b * gradient[mg] * gradient[eg] + a * gradient[eg] ** 2) / np.maximum(determinant, 1e-30)
        gain[impossible | (determinant <= 1e-6 * a * c)] = -1
        gain[chosen] = -1
        best = int(gain.argmax())
        chosen.append(best)
        slots = [best, best + total]
        columns = rest[:, slots].astype(np.float64)
        inverse = np.linalg.inv(rest[np.ix_(slots, slots)].astype(np.float64))
        gradient = gradient - columns @ (inverse @ gradient[slots])
        rest -= ((columns @ inverse) @ columns.T).astype(np.float32)
        rest[slots, slots] += 1e-3
    return [pairs[i] for i in chosen]


def read_pairs(path):
    pairs = []
    for line in open(path):
        words = line.split("#")[0].split()
        if not words:
            continue
        if len(words) != 3 or words[0] not in ("same", "versus") or not set(words[1:]) <= set(PAIR_NAMES):
            raise SystemExit("can't read pair: " + line.strip())
        pairs.append((int(words[0] == "versus"), *(PAIR_NAMES.index(w) for w in words[1:])))
    return pairs


def report(data, name, weights, pairs):
    score = np.concatenate([features(data, i, pairs) @ weights.astype(np.float32) for i in chunks(data.test)])
    error, phase = np.abs(expectancy(score) - data.target[data.test]) * 100, data.phase[data.test] * 24
    parts = error[phase >= 18].mean(), error[(phase >= 8) & (phase < 18)].mean(), error[phase < 8].mean()
    print(f"{name:10} error {error.mean():.3f}   opening {parts[0]:.3f}  middlegame {parts[1]:.3f}  endgame {parts[2]:.3f}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("data", nargs="+")
    parser.add_argument("--out", required=True)
    parser.add_argument("--select", type=int, default=0)
    parser.add_argument("--pairs")
    args = parser.parse_args()

    data = Data(args.data)
    start, tuned = current_weights()
    print(f"{len(data.train)} positions to train, {len(data.test)} held out")
    report(data, "engine", start, [])
    weights, pairs = fit(data, start, tuned, []), []
    report(data, "refit", weights, [])
    if args.select or args.pairs:
        pairs = read_pairs(args.pairs) if args.pairs else select(data, weights, args.select)
        weights = fit(data, start, tuned, pairs)
        report(data, f"{len(pairs)} pairs", weights, pairs)

    count = len(pairs)
    single = [[weights[0], 0.0]] + [[weights[1 + i], weights[6 + i]] for i in range(5)] + [[weights[11 + i], weights[11 + S + i]] for i in range(S)]
    result = {"tempo": weights[0], "material": single[1:6], "raw_values": single[6:], "pairs": [
        {"type": "versus" if p[0] else "same", "a": PAIR_NAMES[p[1]], "b": PAIR_NAMES[p[2]],
         "middlegame": weights[BASE + i], "endgame": weights[BASE + count + i]} for i, p in enumerate(pairs)]}
    with open(args.out + ".json", "w") as file:
        json.dump(result, file, indent=1)
    for p in result["pairs"]:
        print(f"  {p['type']:6} {p['a']:28} {p['b']:28} {p['middlegame']:8.3f} {p['endgame']:8.3f}")
    if not pairs:
        with open(args.out + ".weights", "w") as file:
            file.writelines(f"{mg:.4f} {eg:.4f}\n" for mg, eg in single)


if __name__ == "__main__":
    main()
