# Chess Engine

A small UCI chess engine written from scratch in C++17. It was built step by step: bitboards, move generation, evaluation, search, the UCI protocol, then search improvements and speed work. Each improvement was measured with engine-vs-engine matches. The next goal is an NNUE evaluation.

## Features

**Board and move generation**
- Bitboard representation: 12 piece bitboards and occupancy per side, plus a mailbox `board[64]` for instant piece lookup
- Magic bitboards for rook, bishop and queen attacks. The magics are found at startup with a fixed seed, so the tables are the same on every run
- All moves: castling, en passant, promotion. Moves are generated pseudo-legal, then filtered to legal ones
- `doMove` / `undoMove` with an `Undo` record. The board is changed only through `addPiece` / `removePiece` / `movePiece`
- 64-bit Zobrist key (`pos.key`), updated incrementally with XOR and restored from `Undo`

**Search**
- Iterative deepening with **aspiration windows** (±25 cp from depth 4, widening on fail low/high)
- Negamax alpha-beta with **principal variation search** (PVS)
- **Transposition table**: 64 MB, always-replace, exact/lower/upper bounds, mate scores adjusted by ply
- **Null move pruning** (R = 2, or 3 at depth ≥ 7), skipped in check, in PV nodes and in pawn-only endings
- **Late move reductions** from a log-based table, with re-search on fail high
- **Check extension**: positions in check are searched one ply deeper
- Quiescence search on captures. It generates pseudo-legal captures and checks legality only for moves it actually searches
- Move ordering: TT move, then MVV-LVA captures, then killer moves, then the history heuristic
- Draws by repetition and the 50-move rule

**Evaluation**
- Material plus piece-square tables, tapered between middlegame and endgame by game phase

**Protocol**
- UCI: `uci`, `isready`, `ucinewgame`, `position`, `go`, `quit`, plus `bench`
- `info depth … score cp|mate … nodes … nps … time … pv …` after every completed depth. The PV is read from the hash table and stops at the first repeated position

## Building

You need `g++` with C++17 support (MinGW on Windows works). On Windows/PowerShell:

```powershell
.\build.ps1         # release build -> engine.exe, then starts it
.\build_tests.ps1   # debug build with asserts -> tests.exe, then runs it
```

Or compile by hand:

```sh
g++ -O2 -std=c++17 -Wall -Wextra -flto -DNDEBUG -o engine.exe \
    main.cpp position.cpp attacks.cpp movegen.cpp perft.cpp eval.cpp search.cpp uci.cpp tt.cpp
```

Compile the release build with `-DNDEBUG` on every file at once. `lsb()` is an inline function in a header and contains an `assert`, so mixing files built with and without it breaks the one-definition rule.

> The `Makefile` is out of date. It doesn't list `perft.cpp`, `eval.cpp`, `search.cpp`, `uci.cpp` or `tt.cpp`, so use the scripts above.

## Usage

The engine reads UCI commands from stdin. You can load it into a GUI such as Cute Chess or Arena, or type commands yourself:

```
uci
isready
position startpos moves e2e4 e7e5
go movetime 1000
bestmove ...
```

`go` accepts `depth`, `movetime`, `wtime` and `btime`:
- With `wtime`/`btime`, it uses 1/30 of the remaining clock.
- With no time given, it stops after 5 seconds. This also applies to `go depth N`.

The search runs on the main thread, so `stop` is not supported yet.

### Bench

`bench` searches five fixed positions to depth 9 with a cleared hash table and prints the node count and speed:

```
bench: total nodes 3779758 time 1660 ms nps 2276000
```

The node count is a signature of the search. A change that only makes the engine faster, like the mailbox board or magic bitboards, must leave it unchanged. If it changes, the search changed too. Update this number whenever you intentionally change the search.

## Testing

`tests.exe` (from `build_tests.ps1`) runs unit tests for:
- attack tables and magic bitboards (every blocker subset is compared against a slow reference)
- move generation, perft, and make/unmake round trips (including board/bitboard consistency)
- Zobrist keys and repetition
- evaluation
- search: comparison against plain negamax, mates, stalemate, tactics, time limit
- UCI parsing

## Measuring strength

Every change is tested by playing the new build against the previous one with [fastchess](https://github.com/Disservin/fastchess):

```powershell
# build the current version as bin\new.exe, keep the previous best as bin\base.exe
g++ -O2 -std=c++17 -Wall -Wextra -flto -DNDEBUG -o bin\new.exe main.cpp position.cpp attacks.cpp movegen.cpp perft.cpp eval.cpp search.cpp uci.cpp tt.cpp
.\match.ps1                       # SPRT [0, 10] at 8+0.08, stops when the result is clear
.\match.ps1 -Games 100 -NoSprt    # fixed number of games instead
```

If the new build wins, commit it and copy `bin\new.exe` over `bin\base.exe`. Games are saved as PGN in `matches/`. Both `bin/` and `matches/` are ignored by git.

The matches start from `books/openings.epd`, 300 roughly balanced positions. `make_book.py` builds this book by playing random moves and keeping positions our own engine scores within ±80 cp. It needs `pip install chess`.

### Results so far

| Change | Result vs previous build |
|--------|--------------------------|
| Killer moves + history heuristic | ≈ +110 Elo |
| Null move pruning | ≈ +127 Elo |
| Late move reductions | ≈ +70 Elo |
| Check extension + aspiration windows | ≈ +83 Elo |
| Speed: mailbox, pseudo-legal quiescence, magic bitboards (≈ 2× nps, same nodes) | ≈ +300 Elo at 8+0.08 |

Short matches have wide error bars, and speed gains count for more at fast time controls. Read these as rough sizes, not exact values.

### Self-play

`selfplay.ps1` makes the engine play itself and prints the moves:

```powershell
.\selfplay.ps1                    # 200 ms per move, up to 120 plies
.\selfplay.ps1 -MoveTime 1000     # 1 second per move
.\selfplay.ps1 -MaxPlies 40       # stop after 40 half-moves
.\selfplay.ps1 -Pgn               # print a PGN instead (needs topgn.py)
```

`topgn.py` turns UCI moves into PGN you can paste into [lichess.org/analysis](https://lichess.org/analysis). It needs `pip install chess`:

```powershell
.\selfplay.ps1 | python topgn.py
python topgn.py e2e4 e7e5 g1f3
```

## Project layout

| File | Purpose |
|------|---------|
| `type.h` | Core types, squares, pieces, move encoding |
| `position.h/.cpp` | `Position` struct (bitboards and mailbox), FEN, make/unmake move, null move, check detection, Zobrist keys |
| `attacks.h/.cpp` | Attack tables for knight, king and pawn; magic bitboards for sliding pieces |
| `movegen.h/.cpp` | Pseudo-legal and legal move generation |
| `perft.h/.cpp` | Perft node counting for move generator testing |
| `eval.h/.cpp` | Piece values, piece-square tables, tapered evaluation |
| `search.h/.cpp` | Iterative deepening, aspiration windows, PVS, null move, LMR, quiescence, move ordering |
| `tt.h/.cpp` | Transposition table: entries, probe, store, clear |
| `uci.h/.cpp` | UCI command loop and `bench` |
| `main.cpp` | Entry point: initializes tables, starts the UCI loop |
| `tests.cpp` | Unit tests |
| `match.ps1` | New build vs base build with fastchess (SPRT) |
| `make_book.py`, `books/openings.epd` | Opening book for matches |
| `selfplay.ps1`, `topgn.py` | Self-play and PGN conversion tools |

## Roadmap

- [x] Zobrist hashing with incremental updates in `doMove`
- [x] Transposition table with TT move ordering
- [x] Repetition and 50-move rule detection
- [x] `info` output during search
- [x] Killer moves and history heuristic
- [x] Principal variation search
- [x] Null move pruning
- [x] Late move reductions
- [x] Check extension and aspiration windows
- [x] Speed: mailbox board, pseudo-legal quiescence, magic bitboards, `bench`
- [ ] Data generation: self-play positions labeled with search score and game result
- [ ] Train a first NNUE: (768 → 128) × 2 → 1
- [ ] NNUE inference: accumulator updated in `doMove`/`undoMove`, int16 quantization
- [ ] `stop` command (search on a separate thread)
