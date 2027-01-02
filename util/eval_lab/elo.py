"""Adds up the result lines of "lab match" and prints Elo with a 95% range.

    python elo.py results.txt

The range comes from pairs of games (same opening, swapped colors), not from single games.
"""

import math
import sys
from collections import defaultdict

totals = defaultdict(lambda: [0] * 8)
for line in open(sys.argv[1]):
    words = line.split()
    key = (words[0], words[1], f"{words[2]} ms" if int(words[2]) > 0 else f"depth {-int(words[2])}")
    totals[key] = [a + int(b) for a, b in zip(totals[key], words[5:13])]


def elo(score):
    score = min(max(score, 1e-6), 1 - 1e-6)
    return -400 * math.log10(1 / score - 1)


for (a, b, limit), values in totals.items():
    pairs = values[3:]
    count = sum(pairs)
    mean = sum(i / 4 * n for i, n in enumerate(pairs)) / count
    error = 1.96 * math.sqrt(sum((i / 4 - mean) ** 2 * n for i, n in enumerate(pairs))) / count
    print(f"{a} vs {b}, {limit}: {2 * count} games, +{values[0]} ={values[1]} -{values[2]}, "
          f"Elo {elo(mean):+.0f} [{elo(mean - error):+.0f}, {elo(mean + error):+.0f}]")
