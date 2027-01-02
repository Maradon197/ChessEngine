# Eval lab

Tunes the evaluation, tries out new terms and plays matches between versions. Everything runs in a private copy of the
engine, the repo stays untouched until `apply.py` is run on it. Needs Linux or WSL with g++ 11+, Python with numpy, Stockfish.

| File | Content |
| --- | --- |
| `build.py` | copies the engine, inserts the hooks of `lab.hpp`, compiles `lab.cpp` |
| `lab.cpp` | samples positions, extracts raw values, measures speed, plays matches |
| `label.py` | labels positions with Stockfish, can be stopped and continued |
| `fit.py` | Texel tuning of all weights, with given pairs or picking pairs itself |
| `components.py` | the one number per component that pairs use |
| `apply.py`, `PairTerms.hpp.in` | put weights and pairs into the engine code |
| `elo.py` | match results to Elo with a 95% range |
| `pairs_engine.txt` | the pairs that are in the engine |
| `pairs_selected30.txt` | the best 30 of all pairs by error, weaker in matches |

## From positions to a match

```
python util/eval_lab/build.py ~/lab
cd ~/lab
./lab sample book.epd positions.txt 0 200                      # 200 seconds of self-play, positions inside the search
python label.py positions.txt labels --stockfish ./stockfish   # about 1600 positions per second on 4 threads
cat labels.[0-9]* > labelled.txt
./lab extract labelled.txt data
python fit.py data --out refit
python fit.py data --out mine --pairs my_pairs.txt
python build.py ~/lab_mine --patch mine.json
~/lab_mine/lab match book.epd - refit.weights 0 600 10 >> results.txt    # 10 minutes, 10 ms per move
python elo.py results.txt
```

(`label.py`, `fit.py`, ... stand for `util/eval_lab/...` in the repo.) `-` is the evaluation compiled into that build.
Openings: `noob_4moves.epd` from github.com/official-stockfish/books, shuffled. Use a new offset for every run, or the
same games come up again. To add master games: "game number, tab, FEN" lines from `database/large`.

## What to trust

- Less error is not automatically more Elo. Always compare with a refit WITHOUT the new terms, not only with the old engine.
- Fixed depth (`-6` instead of `10`) shows whether the evaluation judges better, time per move also counts its cost.
- 900 games give about +-20 Elo.
