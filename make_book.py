r"""Build an opening book for engine-vs-engine matches.

Without a book both engines play the same game every time, so match.ps1 starts
each game from a different position. This script plays random legal moves from
the start position, asks our own engine to score the result, and keeps only
roughly balanced positions so neither side starts out winning.

    pip install chess

Usage:
    python make_book.py                         # 300 positions -> books\openings.epd
    python make_book.py -n 500 --plies 10
    python make_book.py --engine bin\base.exe --max-cp 60
"""
import argparse
import random
import sys
from pathlib import Path

try:
    import chess
    import chess.engine
except ImportError:
    sys.exit("python-chess is not installed.  Run:  pip install chess")


def random_opening(rng, plies):
    board = chess.Board()
    for _ in range(plies):
        moves = list(board.legal_moves)
        if not moves:
            return None
        board.push(rng.choice(moves))
    return None if board.is_game_over() else board


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("-n", type=int, default=300, help="number of positions (default 300)")
    ap.add_argument("--plies", type=int, default=8, help="random half-moves from startpos (default 8)")
    ap.add_argument("--max-cp", type=int, default=80, help="keep positions within +/- this many centipawns")
    ap.add_argument("--depth", type=int, default=5, help="engine search depth used to score positions")
    ap.add_argument("--engine", default=r"bin\base.exe")
    ap.add_argument("--out", default=r"books\openings.epd")
    ap.add_argument("--seed", type=int, default=1)
    args = ap.parse_args()

    if not Path(args.engine).exists():
        sys.exit(f"{args.engine} not found - build the engine first")

    rng = random.Random(args.seed)
    seen, book, tried = set(), [], 0
    with chess.engine.SimpleEngine.popen_uci(args.engine) as engine:
        while len(book) < args.n:
            tried += 1
            board = random_opening(rng, args.plies)
            if board is None:
                continue
            epd = board.epd()
            if epd in seen:
                continue
            seen.add(epd)
            info = engine.analyse(board, chess.engine.Limit(depth=args.depth))
            score = info["score"].white()
            if score.is_mate() or abs(score.score()) > args.max_cp:
                continue
            book.append(epd)
            if len(book) % 50 == 0:
                print(f"{len(book)}/{args.n}  (tried {tried})")

    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_text("\n".join(book) + "\n")
    print(f"wrote {len(book)} positions to {args.out}  (kept {len(book)} of {tried} tried)")


if __name__ == "__main__":
    main()
