"""Changes single pieces of a position and compares Rhea with Stockfish, to find out what an eval depends on.

    python probe.py "<FEN>" "a2>e2" "b4-" "a6>c5 b4>b2"

Every argument after the FEN is one variant, several edits in it are separated by spaces:
    a2>e2   move the piece (no chess rules, captures what stands there)
    b4-     remove the piece
    Qd4     put a piece there (uppercase = white, lowercase = black)
    turn    the other side is to move

Evals are pawns from White's view. Needs: pip install chess, Stockfish, rhea_cli.
"""

import argparse
import sys
from pathlib import Path

import chess

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "rhea_cli"))
import rhea
from stockfish import Stockfish


def edit(fen, changes):
    board = chess.Board(fen)
    for change in changes.split():
        if change == "turn":
            board.turn = not board.turn
            board.ep_square = None
        elif ">" in change:
            source, target = (chess.parse_square(square) for square in change.split(">"))
            piece = board.remove_piece_at(source)
            if piece is None:
                raise ValueError(f"no piece to move: {change}")
            board.set_piece_at(target, piece)
        elif change.endswith("-"):
            if board.remove_piece_at(chess.parse_square(change[:-1])) is None:
                raise ValueError(f"no piece to remove: {change}")
        else:
            board.set_piece_at(chess.parse_square(change[1:]), chess.Piece.from_symbol(change[0]))
    board.castling_rights = board.clean_castling_rights()
    if not board.is_valid():
        raise ValueError(f"not a legal position after: {changes}")
    return board.fen()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("fen")
    parser.add_argument("variants", nargs="*")
    parser.add_argument("--nodes", type=int, default=1_000_000, help="Stockfish nodes per position (default 1 million)")
    parser.add_argument("--depth", type=int, default=8, help="Rhea's search depth, 0 = static only (default 8)")
    parser.add_argument("--stockfish", help="path to Stockfish")
    parser.add_argument("--rhea", help="path to rhea_cli")
    args = parser.parse_args()

    names = ["original"] + args.variants
    try:
        fens = [edit(args.fen, "")] + [edit(args.fen, variant) for variant in args.variants]
    except ValueError as error:
        raise SystemExit(str(error))
    results = rhea.run(fens, depth=args.depth, raw=True, cli=args.rhea)
    engine = Stockfish(args.stockfish)

    def pawns(value, fen):
        if value is None:
            return f"{'-':>8}"
        return f"{(value if fen.split()[1] == 'w' else -value) / 100:+8.2f}"

    for name, fen, result in zip(names, fens, results):
        value, line = engine.search(fen, args.nodes)
        moves = [chess.Move.from_uci(move) for move in line[:6]]
        print(f"\n{name}\n  {fen}")
        print(f"  Stockfish {pawns(value, fen)}   its network alone {pawns(engine.static(fen), fen)}")
        print(f"  Rhea      {pawns(result['static'], fen)}   " +
              (f"depth {args.depth}           {pawns(result['search'], fen)}" if args.depth else ""))
        print(f"  Line: {chess.Board(fen).variation_san(moves)}")
        if name != "original" and fen.split()[1] == fens[0].split()[1]:
            print("  Raw values: " + (", ".join(rhea.changed_values(results[0], result)) or "no difference"))
    engine.close()


if __name__ == "__main__":
    main()
