# Flight School

Rhea's test suite. It runs without the GUI (`flightschool` executable) or from the GUI (toolbar → **Flight School**),
and writes a report with charts (`report.html`) plus the same content as tables (`report.md`).

## Running it

From the GUI: **Flight School** in the toolbar. Tick categories or single checks, set the time cap, click **Launch**.
**Quick test** runs a fixed short set instead (perft, perft speed, move ordering, tree shape, where time goes) and
writes a one-page `quick.html`; it isn't compared with earlier runs and doesn't enter the history.
The report opens in the browser when the run is done. Reports go to `%APPDATA%/ChessEngineGUI/flight-school`
(**Reports folder** button). Closing the dialog doesn't stop a run, quitting the app does.

From the command line (build the `flightschool` target, no Qt needed):

```
flightschool                          all checks, reports in ./flight-school-reports
flightschool --list                   all checks with their ids
flightschool --quick                  the quick report only
flightschool --only search,movegen.perft
flightschool --cap 5000 --depth 10 --qdepth 6 --out "%APPDATA%/ChessEngineGUI/flight-school"
```

Exit code 1 if a check failed, so it can run in CI or a pre-push hook. Build in **Release**: Debug timings are
meaningless (the report warns about it).

## What gets written

```
<report folder>/
  latest.html, latest.md          the newest full report
  latest-quick.html, .md          the newest quick report
  2026-11-29_18-30-12/            one folder per run (…-quick for quick runs)
  history/2026-11-29_18-30-12.tsv the run's metrics
```

Every run compares itself with the previous one in the same folder: bars get a white tick at the old value
and a "was ..." note, green if it got better by 10% or more, red if worse. Use the same report folder for the
GUI and the command line if you want one history (`--out`).

## The checks

| Category | Check | What it tells you |
|---|---|---|
| Move generation | Perft correctness | Leaf counts of 6 reference positions against the known numbers |
| | Perft speed | Leaf nodes per second |
| | Component timing | ns per call: legal / pseudo-legal / captures-only lists, make+unmake, attack lookups |
| | Captures-only generator | Quiescence's capture list equals the capture-flagged moves of the full list |
| | Move flags | Capture / en passant / castle / promotion bits match the board |
| Rules & board | Make / unmake | Random games: every move undone bit for bit, board invariants hold |
| | Game end detection | Mate, stalemate, insufficient material, fifty moves, threefold |
| | FEN round trip | The FEN code (`util/notation/Fen.hpp`) |
| Evaluation | Evaluation speed | ns per `overallScore` |
| | Colour symmetry | Mirrored position with colours swapped scores the same |
| | Sanity | Material expectations, scores of the library positions |
| | Shared raw values | The raw values the search uses must equal those of the single component functions |
| | Principles | Which principles are implemented, their value range and cost |
| Search | Depth and time | Time to depth (columns, log scale), nodes per iteration and search speed of one iterative deepening search per position |
| | Iterations | What the deepening costs: time of the earlier iterations, time lost to the iteration the cap cuts off, how the best move develops from depth to depth |
| | Move ordering | First-move cutoff rate, moves tried until a cutoff (at depth 5) |
| | Tree shape | Effective branching factor, quiescence share, seldepth |
| | Where time goes | Modelled split: evaluation, move ordering, pseudo-legal generation, slider attacks, check tests, make/unmake, draw checks, the probe itself, rest |
| | Determinism | Same search twice, same result |
| Tactics | Tactics suite | Mates, forks, hanging and poisoned material: found, at which depth |
| | Mate scores | Mate distance in the score, stalemate = 0, game over at the root |

## How the search is measured

No engine code was changed for this. The searcher already reports every move it enters and leaves through
`SearchObserver`; Flight School's `SearchProbe` (Internal.cpp) counts nodes, evaluations, cutoffs and their move
index from that.

Every search runs open-ended (`SearchLimits::ITERATIVE_DEEPENING`, with the cap as the engine's own time limit),
because only then does the engine report all its iterations (`beginIteration`); a fixed depth would hide every
iteration but the last. The probe records each iteration on its own and enforces the depth limit: when the iteration
after it begins, it sets the searcher's stop flag. Cancelling sets the same flag. So each benchmark position gets
exactly one search, like the engine thinks in a game, and time, nodes and speed all come from that one search.

The time split multiplies counted calls with the cost per call measured on each position. Slider attacks are the
rook and bishop lookups of move generation and of the check tests (move ordering keeps its own). Move ordering only
gets a segment when `Searcher::orderMoves` is callable from outside (public, or a friend): Flight School detects that
at compile time, until then the last segment is "Move ordering + rest".

Note for `SearchObserver` users: `leaveNode(score)` gets the score **from the parent's view** (already negated).

What it needs outside this folder: `BoardState::setPosition()` and the FEN code in `util/notation/Fen.hpp`.

## Adding things

- A position: `Positions.cpp`. Check FENs, perft numbers and best moves with another tool first (python-chess:
  `pip install chess`).
- A check: write `CheckResult checkSomething(Context&)` in one of `checks/*.cpp`, declare it in `Internal.hpp`,
  add a line to the registry in `FlightSchool.cpp`. It shows up in the GUI and the CLI automatically.
  Fill `result.blocks` with `BarChart`, `StackChart`, `LineChart`, `Table` or `Note`; the report draws them.
  Give numbers worth tracking a `Metric` (stable id) so the next run can compare.
