"""Minimal Stockfish wrapper. Centipawns from the side to move's view, mates as +-(10000 - moves)."""

import re
import shutil
import subprocess


def find_stockfish():
    path = shutil.which("stockfish") or shutil.which("stockfish", path="/usr/games")
    if not path:
        raise SystemExit("Stockfish not found: put it on the PATH or pass --stockfish <path>")
    return path


class Stockfish:
    def __init__(self, path=None, hash_mb=256):
        self.process = subprocess.Popen([path or find_stockfish()], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                        text=True, bufsize=1)
        self._send("uci")
        self._read_until("uciok")
        self._send(f"setoption name Hash value {hash_mb}")

    def _send(self, command):
        self.process.stdin.write(command + "\n")
        self.process.stdin.flush()

    def _read_until(self, start):
        lines = []
        while True:
            line = self.process.stdout.readline()
            if not line:
                raise RuntimeError("Stockfish stopped unexpectedly")
            lines.append(line.strip())
            if line.startswith(start):
                return lines

    def static(self, fen):
        """The network alone, no search. None in check."""
        self._send("position fen " + fen)
        self._send("eval")
        self._send("isready")
        for line in self._read_until("readyok"):
            match = re.match(r"NNUE evaluation\s+([+-]?[\d.]+)", line)
            if match:
                value = round(float(match[1]) * 100)
                return value if fen.split()[1] == "w" else -value
        return None

    def search(self, fen, nodes):
        """(eval, principal variation as UCI moves)"""
        self._send("ucinewgame")
        self._send("position fen " + fen)
        self._send(f"go nodes {nodes}")
        result = None
        for line in self._read_until("bestmove"):
            match = re.search(r" score (cp|mate) (-?\d+) .*?\bpv (.*)", line)
            if match and "bound" not in line:
                value = int(match[2])
                if match[1] == "mate":
                    value = 10000 - value if value > 0 else -10000 - value
                result = value, match[3].split()
        if result is None:
            raise RuntimeError("no Stockfish result for " + fen)
        return result

    def close(self):
        self._send("quit")
        self.process.wait()
