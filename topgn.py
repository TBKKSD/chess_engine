r"""Convert a list of UCI moves into a PGN you can paste into lichess.org/analysis.

The engine speaks UCI long algebraic notation (b1c3, e7e8q). PGN wants SAN
(Nc3, e8=Q+), which needs the board state to disambiguate, so we let
python-chess do the work.

    pip install chess

Usage:
    .\selfplay.ps1 | python topgn.py            # pipe a self-play game straight in
    python topgn.py b1c3 b8c6 d2d3              # or pass the moves as arguments
    python topgn.py < moves.txt

Anything that is not a UCI move is ignored, so piping the whole selfplay
output (with its numbered lines and trailing text) works fine.
"""
import re
import sys

try:
    import chess
    import chess.pgn
except ImportError:
    sys.exit("python-chess is not installed.  Run:  pip install chess")

UCI_RE = re.compile(r"^[a-h][1-8][a-h][1-8][nbrq]?$")


def collect_moves(argv):
    text = " ".join(argv) if argv else sys.stdin.read()
    # PowerShell prepends a UTF-8 BOM when it pipes into a native executable,
    # which would otherwise glue itself to the first move and fail the match.
    text = text.replace("﻿", "")
    return [tok for tok in text.split() if UCI_RE.match(tok)]


def main():
    tokens = collect_moves(sys.argv[1:])
    if not tokens:
        sys.exit("No UCI moves found in the input.")

    board = chess.Board()
    game = chess.pgn.Game()
    game.headers["Event"] = "Engine self-play"
    game.headers["White"] = "MyEngine"
    game.headers["Black"] = "MyEngine"
    node = game

    for tok in tokens:
        move = chess.Move.from_uci(tok)
        if move not in board.legal_moves:
            print(f"; stopped: {tok} is not legal here")
            break
        node = node.add_variation(move)
        board.push(move)

    if board.is_checkmate():
        game.headers["Result"] = "0-1" if board.turn == chess.WHITE else "1-0"
    elif board.is_stalemate() or board.is_insufficient_material():
        game.headers["Result"] = "1/2-1/2"
    else:
        game.headers["Result"] = "*"

    print(game)
    # A ";" comment runs to end of line in PGN, so this stays paste-safe.
    print()
    print(f"; final FEN: {board.fen()}")


if __name__ == "__main__":
    main()
