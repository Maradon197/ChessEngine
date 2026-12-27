# GUI – using the Doorman

Folders (each is an include directory, headers are included by name alone):

| Folder      | What lives there                                                                 |
|-------------|----------------------------------------------------------------------------------|
| `common/`   | `Doorman`, shared types (`GuiTypes`, `MoveBits`), theme colours, key bindings    |
| `board/`    | the board, its board-control tint (`ControlField`), the move tree overlay        |
| `analysis/` | the analysis sidebar and its cards: score, criteria, positional insights, principles |
| `search/`   | search recording, the search window and its tree, depth bar, search settings     |
| `play/`     | the play view and its new-game / game-over card                                  |
| `games/`    | saved games: the library on disk and the game list sidebar                       |
| `window/`   | main window, toolbar, view switch, tutorial, FEN dialog, Flight School launcher  |

`Doorman` is the only object the rest of the project talks to. Widgets register themselves with it; nothing touches a widget directly. `app/main.cpp` shows the complete wiring with the core:

```cpp
QApplication application(argc, argv);
Doorman doorman;
MainWindow window(doorman);   // creates and attaches all widgets
// connect core <-> doorman here (see app/main.cpp)
window.show();
return QApplication::exec();
```

The widgets depend on the core only through `DataTypes.hpp` (exception: `FenDialog` reads and checks FENs with `Fen.hpp` and `AttackDetector.hpp`); the core never includes anything from `gui/`.

## IN – core → GUI (public functions, callable from any thread)

| Area        | Functions                                                                                                                                                |
| ----------- | -------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Board       | `setPosition`, `playMove(move, label)`, `setLegalMoves`, `clearLegalMoves`, `setLastMove`, `clearLastMove`, `setBoardOrientation`, `setBoardInteractive` |
| Annotations | `setUserHighlights/Arrows`, `clearUserAnnotations`, `setEngineHighlights/Arrows`, `setEvidence` (squares and thin arrows in their own colour), `clearEngineAnnotations`                                               |
| Evaluation  | `setOverallCentipawns`, `setOverallMate`, `clearOverallEval`, `setCriterion(EvalCriterion, -3..3)`, `clearCriteria`                                      |
| Insights    | `setInsights(PositionalInsights)` – "Positional insights" card: the 3 components that add most to the evaluation and the 3 that take most from it (raw values x Texel-tuned weights, in centipawns), and up to 6 that a move changes most |
| Move tree   | `setTreeOrigin`, `addTreeNode(parent, move, position, label)` → id, `removeTreeNode`, `clearTree`, `setCurrentTreeNode`                                  |
| Principles  | `setPrinciples(list)`, `setPrincipleEnabled(title, enabled)`, `setPrincipleUseful(title, useful)`, `setPrincipleProblems(texts)`                       |
| Appearance  | `setThemeMode`, `setColor(ColorRole, 0xAARRGGBB)`, `resetColors`                                                                                         |
| Queries     | `getMovesToTreeNode(id)` (GUI thread), `getPosition()`, `getCurrentTreeNode()`, `getUserHighlights()`, `getUserArrows()`, `getThemeMode()`, `getColor()`, `getPrinciples()` |

## OUT – GUI → core (Qt signals, emitted in the GUI thread)

| Signal                                          | Meaning                                                                                                                                                                 |
| ----------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `moveAttempted(Move)`                           | User dragged/clicked a move. Not validated – verify it, then answer with `playMove`. Carries the full move (flags) if it was in the legal list, otherwise only from/to. |
| `squareSelected(Square)` / `selectionCleared()` | Piece picked up or dirty-selected / selection ended.                                                                                                                    |
| `userAnnotationsChanged(highlights, arrows)`    | User toggled a highlight/arrow (or cleared them with a left click).                                                                                                     |
| `treeNodeSelected(NodeId, Position)`            | User went to another move (M overlay or ←/→). The board already shows that position.                                                                                     |
| `principleEnabledChanged(title, bool)`        | User switched a principle on or off in the principle drawer (Ctrl+Space). `getPrinciples()` always returns the current choice.                                         |
| `principlesRefreshRequested()`                | User pressed Refresh in the principle drawer: reload the principle file and pass it to `setPrinciples`.                                                                |
| `insightHovered(InsightHover)`               | The mouse is on a component in the "Positional insights" card (component `COUNT`: on none any more). Show what it is about with `setEvidence`. |
| `insightSourceChosen(InsightSource)`         | User chose which move the changes are about: the last one, the engine's or the drawn one. |
| `engineMoveRequested(Position)`               | Play view: after a move (or on entering it) the engine's side is to move. Answer with the engine's move the same way as a user move. Nothing answers yet.               |


## Rules

- Setters never emit signals, so reacting to a signal with setters cannot loop.
- The current tree node always holds the board position. `playMove` follows an existing child with the same move, otherwise it forks a new branch; `setPosition` overwrites the position stored in the current node (use it after `playMove` to send the core's authoritative position).
- `playMove` itself only shifts pieces on screen (incl. castle rook, en passant, promotion).
- `setPosition`/`playMove`/selecting a node clear the legal moves; send the new list afterwards.
- Labels: pass SAN to `playMove`/`addTreeNode`; without a label the tree shows coordinates (`e2e4`).
- `Highlight` and `Arrow` are distinct types; convert with `toSquare()` / `toMove()` (an arrow keeps only from/to bits).
- Right-click highlights a square, right-drag draws an arrow; shift + right-drag moves the piece as a ghost instead: a see-through copy on the target square (colour role "My ghost pieces", blue by default) with the original barely visible and a piece it lands on hidden (ghosts from empty squares stay arrows). A left click clears highlights, arrows and ghosts. Both kinds count as drawn moves for the analysis (`getUserArrows`). Above and below the board, each side's strip shows the opponent's pieces it has taken and "+n" for the side ahead in material.
- Premoves (play view, `Doorman::setPremoveSide`): while the engine thinks, left-dragging or clicking the user's own pieces sets one premove (colour role "Premove"), a left click elsewhere drops it. Once the engine's move lands the core takes it (`takePremove`), loads the legal moves of its square and tries it (`playPremove`), a promotion asks for the piece then. Before the engine's move lands its piece's square flashes briefly (`flashSquare`).
- Board control (analysis): `setSquareValues` feeds a grayscale field (`ControlField`) that is laid over the squares as a tint while `setControlTintShown` is on; the sidebar slider picks how many plies down the engine's best line it looks (0 = off, last step = to the line's end). A second slider sets its strength (`setControlTintStrength`); both sit in the sidebar's Display section, apart from the Engine section's search settings. The overall score has its own card at the top of the sidebar (`EvalScoreWidget`).
- Node ids are assigned by the Doorman; `ROOT_NODE` (0) is the start position.
- Promotion picker: appears only if the legal list holds several promotion moves for the dropped square.
- New game: `clearTree()` then `setPosition(start)`. For another starting position also call `setTreeOrigin`, so the move numbers fit.
- "Set up FEN…" in the toolbar opens a position in the analysis as the root of a fresh move tree. Its games can't be saved: the PGN code only knows the usual starting position.
- The move tree is an overlay shown while M is held: the cursor is hidden, mouse movement pans the tree and the node closest to the middle is selected (same as a click). ←/→ step through the tree when the overlay is closed.
- Two views, switched with Ctrl+Tab or the Analysis | Play pill in the toolbar: Analysis is everything above; Play shows the same board (the one `BoardWidget` moves between the views, so position and move tree are shared) with two clocks and no evaluation, principles or move tree, and their keys do nothing there. The user plays the color at the bottom. The clocks are display only (`GameClock`): a flag shows up, the result is the core's business. F toggles focus mode (fullscreen, Play only), Esc leaves it.
- The principle drawer slides up on Ctrl+Space and hides again on Ctrl+Space, Esc or a click above it. The Target Elo slider (starts at 600) switches on everything spotted at or below the target and switches off the rest; principles seen for the first time take their state from it. Principles come from `data/principles.json` (layout documented in the file, read by `util/PrincipleLoader`), identified by their unique title. `setPrinciples` keeps the enabled/useful state of titles it already knows. The difficulty tag follows from `spotElo`. Principles the engine hasn't marked `useful` show an orange "!".
