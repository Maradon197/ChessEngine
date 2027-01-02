# Util

Everything on top of the core that the search doesn't need.

| Folder | Content |
| --- | --- |
| `notation/` | FEN in and out, move names (library ChessUtil) |
| `pgn/` | PGN reader and writer (library ChessUtil) |
| `rhea_cli/` | Rhea without the GUI: FENs in, eval, search result and raw component values out. `rhea.py` makes it usable from Python |
| `game_timer/` | plays through PGN games and measures how long Rhea searches each position, per depth |
| `position_extractor/` | computes component values and Rhea's eval for millions of labelled positions, writes `database/large` |
| `sibling_finder/` | finds positions with nearly the same component values but very different labels |
| `probe/` | moves single pieces of a position and compares Rhea with Stockfish |
| `eval_lab/` | tunes the evaluation, tries out component pairs and plays matches between versions (own README) |

`rhea_cli`, `game_timer` and `position_extractor` are CMake targets, build them in Release. The Python tools need `pip install numpy faiss-cpu chess`; `probe` also needs Stockfish on the PATH or `--stockfish <path>`.

```
echo 6r1/3k4/8/8/4R1P1/6K1/8/8 b - - 8 71 | rhea_cli --depth 8 --raw
game_timer --depth 11 --depth 12 game.pgn
position_extractor <ChessData folder> database/large
python util/sibling_finder/find_siblings.py siblings.csv --sample 1000000
python util/probe/probe.py "q4rk1/2p3pp/4b3/3p4/p2Ppb2/P1P4P/QP1N1PP1/2KR3R b - - 1 18" "a2>e2" "a4>a5"
```

The comment at the top of each tool lists its options.
