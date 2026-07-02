# RoboZZle for the Sega Master System

A port of the RoboZZle puzzle-programming game to the Sega Master System,
built with [devkitSMS](https://github.com/sverx/devkitSMS) / SMSlib and
SDCC — including the entire offline puzzle database (10,137 puzzles) in a
1MB banked ROM.

## Sources

- The game logic (`src/engine.c`) is ported from the Java source of
  **[lostmsu/RoboZZle-Droid](https://github.com/lostmsu/RoboZZle-Droid)**,
  an Android port of the original RoboZZle web game.
- The puzzle database (`tools/pack.py`'s input) comes from
  **[jefferson-jscode/RoboZZle-Droid](https://github.com/jefferson-jscode/RoboZZle-Droid)**,
  a fork of the above that bundles an offline SQLite database of levels
  (`assets/databases/ROBOZZLE`) — the original repo has no puzzle data of
  its own, since the live app streams levels from a web service instead.

## What this is (and isn't)

RoboZZle-Droid is an Android app: normally it streams puzzles from a web
service, plus login, achievements, comments, telemetry, etc. None of that
has an SMS equivalent — real SMS hardware has no network — so this port
keeps what actually plays.

- `src/engine.c` is a line-by-line port of `ProgramState.step()` (same
  state machine: instruction pointer, color-conditioned skips, a call
  stack for subroutine/recursive calls, WIN/FALL/PROGRAM-ENDED/
  STACK-OVERFLOW/MAX-STEPS outcomes). The one deliberate deviation is the
  call-stack depth: the original allows 4096 (effectively "unbounded, as
  an infinite-loop guard"); this port uses 48, which is ample for real
  solutions and just triggers the overflow guard sooner on a genuinely
  broken program. Function length allows up to 10 instructions per slot,
  matching the longest functions used anywhere in the real puzzle
  database.
- All Android UI/achievements/login/network/telemetry code was left
  behind; the SMS version has its own tile/sprite-based UI (`src/ui.c`,
  `src/tiles.c`) with a paginated puzzle browser (10,000+ entries don't
  fit a scrolling list the way the Android app shows them).

## The puzzle list

10,137 puzzles total, in three groups, back to back:

1. **Indices 0-6** — seven original tutorial puzzles ("First Steps,"
   "Turn," "Keep Going," "Helper Function," "Follow the Colors," "Painter,"
   "Fork in the Road"), hand-authored for the very first version of this
   port, before it had access to the real database. Kept as a gentle
   intro, each independently verified solvable.
2. **Indices 7-63** — 57 puzzles authored by `igoro` (RoboZZle's creator)
   or with a blank `submittedBy`. These sit at the very lowest IDs in the
   database and read like a deliberate hand-made progression ("Star-studded
   path I/II/III/IV," etc.), so they're treated as "the standard set."
3. **Indices 64+** — everything else: ~10,073 puzzles from the other
   ~1,800 contributors to the original site, sorted by difficulty then id.
   (The difficulty field is user-submitted on the original site and
   somewhat noisy — treat it as a rough guide, not a strict curriculum.)

`about` (flavor text) isn't included — only what's needed to actually play
(grid, robot, functions, allowed colors, title).

## Controls

**Browse puzzles:**
- D-Pad Up/Down — move the selection
- D-Pad Left/Right — jump a full page (14 puzzles) forward/back
- Hold Button 2 + Up/Down — jump 10 pages (140 puzzles) at a time
- Button 1 — open the selected puzzle

**Editor:**
- D-Pad Up/Down — switch function (F1–F5)
- D-Pad Left/Right — move between instruction slots
- Button 1 — cycle the action in the selected slot (empty → forward → turn
  left → turn right → paint red/green/blue, if the puzzle allows painting →
  call F1..F5, for any function the puzzle actually gives you → back to empty)
- Button 2 — cycle the slot's color condition (any → red → green → blue)
- Pause — run the program
- **Button 1 + Button 2 together** — back out to the puzzle browser at any
  time (from the editor, mid-run, or the result screen)

**Running:** Pause stops and resets back to the editor at any time.

**Result screen:** Button 1 goes to the next puzzle (after a win), Button 2
resets and goes back to the editor to retry.

## How the puzzle data is stored

SMS carts address memory through the SEGA mapper: a fixed 32KB region
(banks 0+1, holding all the code) plus a paged 16KB window (slot 2, banks
2 and up) that gets bank-switched in and out via `SMS_mapROMBank()`.

`tools/pack.py` encodes each puzzle as: a length-prefixed title, robot
start position/direction, per-function instruction-count limits, the
allowed paint colors, then the 16×12 grid run-length-encoded (each cell is
one of 7 symbols — wall, or floor/star × red/green/blue — and runs up to
32 identical cells pack into a single byte; average puzzle compresses from
192 bytes down to about 60). Records are packed back-to-back into 16KB
banks, 52 of them, never splitting a record across a bank boundary. A
separate small index (2 more banks, 3 bytes per puzzle: bank number +
offset) lets the game jump straight to any puzzle by its position in the
list without scanning.

At runtime, `src/puzzle_bank.c` maps the index bank, reads a puzzle's
(bank, offset), maps that data bank, and decodes directly into the
engine's RAM state — the ROM banking is completely invisible to
`engine.c`, which just sees plain arrays.

The 54 data/index banks are generated as C source (`banks/bankN.c`, one
`const unsigned char[]` per bank, compiled with `--constseg BANKN`) rather
than hand-written assembly — SDCC compiles a 16KB array in well under a
second, and this sidesteps an obscure `sdasz80`/`sdld` linker quirk where
hand-declared `.area NAME (ABS)` sections with numeric-suffixed names
occasionally get merged across unrelated banks.

## Building

Requires `sdcc`, devkitSMS as a sibling directory, and `makesms` (built
from `devkitSMS/makesms/src`, or use the prebuilt binary under
`devkitSMS/makesms/Linux/` or `.../Windows/`) on your `PATH`:

```
sudo apt-get install sdcc
git clone https://github.com/sverx/devkitSMS ../devkitSMS   # relative to this folder
gcc -O2 -o /usr/local/bin/makesms ../devkitSMS/makesms/src/makesms.c
```

The banked puzzle data (`banks/bankN.c`, `banks.mk`) isn't included in this
archive — regenerate it from your own copy of the offline RoboZZle-Droid
SQLite database (`assets/databases/ROBOZZLE`, from
[jefferson-jscode/RoboZZle-Droid](https://github.com/jefferson-jscode/RoboZZle-Droid)):

```
python3 tools/pack.py   # edit DB_PATH at the top of the script first
```

This writes `banks/bankN.c` for every bank plus `src/puzzle_bank_meta.h`
and `banks.mk`. Then:

```
make
```

produces `robozzle.sms` — a 1MB banked ROM, ready for any SMS emulator or
a reprogrammable SEGA-mapper flash cart (see devkitSMS's README for
cartridge hardware options; 1MB needs an 8Mbit-capable board).

**Note on `ihx2sms`:** devkitSMS ships two ROM-building tools.
`ihx2sms` guesses bank boundaries heuristically from a text pattern in the
address map and does *not* handle this project's addressing scheme
correctly (it undercounts banks badly). `makesms` reads the actual IHX
bank markers directly and is what this Makefile uses — if you're adapting
this build, use `makesms`, not `ihx2sms`, for anything with more than a
couple of banks.

## Source layout

- `src/robozzle.h` — shared types/constants
- `src/engine.c` — the ported simulation (`engine_step()` etc.), operating
  on plain RAM globals rather than a ROM `Puzzle` struct
- `src/puzzle_bank.c` — banked ROM access: index lookup, title reads for
  the browser, and full puzzle decode (RLE grid + metadata) into RAM
- `src/tiles.c` — tile/palette generation (icons are built at boot from
  small 1bpp shapes tinted per condition-color via `SMS_load1bppTiles`)
- `src/ui.c` — grid/editor/sprite rendering, plus the paginated browser
- `src/main.c` — menu / edit / run / result state machine and input
  handling
- `tools/pack.py` — reads the RoboZZle SQLite database, prepends the 7
  original puzzles, sorts everything, and generates the banked puzzle data
- `banks.mk` — generated by `pack.py`; lists the bank object files and
  their linker addresses (included by the main Makefile)

## Known limitations

- I verified the *puzzle data* by decoding it back out of the built ROM
  and diffing against the source database (spot-checked records matched
  exactly, including the first, last, and several in between, plus all 7
  original puzzles re-verified solvable against a reference simulator
  after being merged in), and the *engine logic* against an independent
  Python re-implementation early in this project. I wasn't able to get a
  headless SMS emulator running screenshots inside this sandbox (every
  option I tried — osmose, MAME's SMS driver requiring a copyrighted BIOS —
  hit a dead end), so the puzzle browser hasn't been visually confirmed
  the way the single-puzzle editor was with earlier screenshots. Worth a
  look at paging, the ×10-page jump, and titles near bank boundaries if
  something seems off.
