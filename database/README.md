# Database

Quiet positions, labelled by Stockfish and Rhea. All evals are centipawns from the side to move's view, "own" is always the side to move.

## large/ (7.7 million positions, about 4.6 GB, not in git)

For tuning and training. Row n is the same position in every file, the `.npy` files open with `numpy.load`.

| File | Content |
| --- | --- |
| `fens.txt` | one FEN per line |
| `raw_values.npy` | raw values of all components (129 own, then 129 enemy), order as in `AllRawValues.hpp` |
| `material.npy` | number of pawns, knights, bishops, rooks, queens: own, then enemy |
| `label.npy` | Stockfish search label from 2020. x 0.6 roughly matches Stockfish 16 |
| `rhea_static.npy` | Rhea's static eval |
| `game.npy` | game number. Split training and test data by it, neighbouring positions are almost the same |

Rebuild it after changing a component: `raw_values.npy` and `rhea_static.npy` belong to the engine version that wrote them (at the moment 0592264).

```
git clone --depth 1 https://github.com/r2dev2/ChessData      (about 6 GB)
position_extractor ChessData database/large
```

## small/ (11,903 positions)

Pairs of sibling positions: nearly the same component values, same material, but very different 2020 labels. Made for testing blind spots. Don't train on it, it only holds extreme cases.

`positions.csv`

| Column | Content |
| --- | --- |
| `id`, `fen` | |
| `label_2020` | the label from the large set |
| `stockfish_static` | Stockfish 16's network without search |
| `stockfish_100k` | Stockfish 16 with 100,000 nodes. +-(10000 - n) = mate in n |
| `rhea_static`, `rhea_depth8`, `rhea_move` | Rhea at 0592264, quiescence depth 10 |

`pairs.csv` (7,959 pairs)

| Column | Content |
| --- | --- |
| `better`, `worse` | ids of the two positions, by `stockfish_100k` |
| `stockfish_gap` | difference in points of win expectancy, 100 / (1 + exp(-0.00368 cp)) |
| `distance`, `differing_values` | how far the raw values are apart (each scaled by its spread) and how many differ |
| `same_game` | both positions come from the same game |
| `blind_spot` | 1 for the 889 pairs where Stockfish's network sees at least half of the gap without search, but Rhea's static eval sees at most 5 points and her depth 8 search less than 45% of it |

Source of the positions and 2020 labels: [ChessData](https://github.com/r2dev2/ChessData).
