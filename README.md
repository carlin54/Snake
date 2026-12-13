# Snake, solved

<p align="center">
  <img src="docs/hamiltonian.gif" alt="The Hamiltonian-cycle solver filling a 10x10 board" width="320">
</p>

A terminal Snake game in C++17 with an autopilot that **always wins**: it fills
every cell of the board without ever crashing. The animation above is a real
recording of the solver (10x10 board, seed 3, 1,327 ticks). The faint line is
the route it is built on; the snake cuts across it while it is short and
follows it exactly once it is long.

## How the solver works

### 1. Build a Hamiltonian cycle

A Hamiltonian cycle is a closed path through the grid that visits every cell
exactly once. A snake that just follows one forever can never hit itself:
its body always occupies a contiguous stretch of the cycle, and the cell in
front of the head is always either empty or the tail that is about to move
out of the way. Sooner or later it passes over every apple, so it fills the
board.

The solver uses a simple zig-zag cycle: along the top row, back and forth
through the remaining rows (skipping column 0), then up column 0 to the
start. This needs an even number of rows (or columns, by transposing).

On a board where both sides are odd, **no Hamiltonian cycle exists**. Colour
the grid like a chessboard: every move changes colour, so any closed tour has
equally many black and white cells, but an odd x odd board has one more of one
colour. The solver refuses such boards instead of pretending.

### 2. Take shortcuts, but only safe ones

Pure cycle-following is slow: on average the apple is half a lap away. So the
solver allows the head to jump across the cycle, under one rule:

> Walking forward along the cycle from the head, every cell must be empty
> until you reach the tail.

A move to a neighbouring cell is allowed only if it lands inside that empty
stretch (or on the tail, which moves away that same tick). Such a move skips
only empty cells, so the rule still holds afterwards. Because of that:

- **The snake can't crash.** The head only ever lands in the empty stretch.
- **It can't get stuck.** The next cell on the cycle is always allowed.
- **It always reaches the apple.** Among the allowed moves it takes the one
  with the shortest distance along the cycle to the apple. That distance
  drops by at least one every tick, so each apple is eaten within
  `width x height` ticks.

Never dying and always eating the next apple means the board fills up.

### 3. Stop taking shortcuts at half the board

Every shortcut leaves skipped cells behind the head. Once the snake is long,
new apples keep landing in those gaps, and each one costs a full lap. So the
solver only takes shortcuts while the snake covers less than half the board,
then follows the cycle. This doesn't affect safety, only speed. Measured over
100 games on 20x20:

| Shortcut policy          | Average ticks to win |
|--------------------------|---------------------:|
| Never (pure cycle)       |               39,631 |
| Always                   |               37,832 |
| Only below half the board|           **20,758** |

## Why not just chase the apple?

The intuitive rule, and the idea this project started from, is to look at
each of the three moves and ask:

1. Is the cell safe?
2. After taking it, can the head still reach the tail?
3. Of the moves that pass, which has the shortest path to the apple?

This is the `onestep` solver. Two more versions plan further. Both only take
the shortest path to the apple if the head could still reach the tail after
*eating* it. Otherwise `greedy` chases its tail while staying away from the
apple, and `safepath` follows the longest path to its tail it can find, to
stall while the body moves out of the way.

<p align="center">
  <img src="docs/onestep.gif" alt="The one-step solver circling forever at 45/100" width="200">
</p>

Neither ever crashed: the tail check does its job. They fail differently:
they get **stuck in a loop**. Near the apple there's one move that would cut
the head off from the tail, so the rule rejects it. The snake swings round
its own body, arrives back in exactly the same position, gets rejected again,
and circles forever (above: stuck at 45/100 with the apple in plain view).
Every solver here is deterministic and the apple only moves when eaten, so
once the snake's position repeats it will repeat forever. The benchmark
detects that exact repeat rather than guessing with a timeout.

| Board | Solver      | Won           | Crashed | Stuck in a loop | Average board filled |
|-------|-------------|--------------:|--------:|----------------:|---------------------:|
| 10x10 | hamiltonian | **500 / 500** | 0       | 0               | 100%                 |
| 10x10 | greedy      | 118 / 500     | 0       | 382             | 74%                  |
| 10x10 | onestep     | 26 / 500      | 0       | 474             | 46%                  |
| 10x10 | safepath    | 119 / 500     | 0       | 381             | 96%                  |
| 20x20 | hamiltonian | **100 / 100** | 0       | 0               | 100%                 |
| 20x20 | greedy      | 6 / 100       | 0       | 94              | 48%                  |
| 20x20 | onestep     | 1 / 100       | 0       | 99              | 28%                  |
| 20x20 | safepath    | 2 / 100       | 0       | 98              | 98%                  |

`safepath` gets much further, typically to 93-98% of the board, and then
fails the same way. With a handful of isolated empty cells left, chasing the
tail locks the snake into a lap of its own body that doesn't pass through the
apple. There's no room left to detour, so that lap repeats forever. That's
exactly what a Hamiltonian cycle prevents: its lap goes through every cell.

A stricter tail check can't fix this, because it only rejects more moves.
In a quick experiment (not kept in the code), requiring the tail to be at
least 2 or 3 steps away after each move cut 10x10 wins to 21 and 1 out of
500, and started causing crashes: when every move fails the check, the
fallback picks one anyway, and it is often fatal. The
problem is that the rule only protects against dying, not against making no
progress. Better-tuned versions of these heuristics win more often, but
nothing about them guarantees a win.

Safety doesn't cost speed either. On the games greedy does win, it averages
about 1,800 ticks on 10x10 and 25,500 on 20x20, against 1,440 and 20,800 for
the Hamiltonian solver.

## How sure is "always wins"?

- The safety argument above is a proof sketch, not a formal proof.
- `tests/test_solvers.cpp` checks that the cycle is valid on several board
  shapes and plays hundreds of seeded games on boards from 2x2 to 16x12,
  including the extreme shortcut policies (never and always), and requires a
  win in every one.
- The benchmark has won every game it has been run on, including 40x30.

## Build and run

Needs CMake 3.14+ and a C++17 compiler. No other dependencies; the terminal
display uses ANSI escape codes (Linux, macOS, WSL).

```sh
cmake -S . -B build
cmake --build build
./build/snake                       # watch the solver on a 16x12 board
./build/snake --solver human        # play it yourself (arrow keys or WASD, q quits)
./build/snake --solver onestep --size 10x10
```

Options:

| Option          | Meaning                                                       |
|-----------------|---------------------------------------------------------------|
| `--solver NAME` | `hamiltonian` (default), `greedy`, `safepath`, `onestep`, or `human` |
| `--size WxH`    | board size (default `16x12`)                                  |
| `--delay MS`    | milliseconds per tick when drawing (default 40)               |
| `--seed N`      | seed for apple placement, for reproducible games              |
| `--games N`     | play N games without drawing and print statistics             |
| `--record FILE` | play one game without drawing and save every frame            |

Run the tests and a benchmark:

```sh
ctest --test-dir build --output-on-failure
./build/snake --size 20x20 --games 100 --seed 1
./build/snake --size 20x20 --games 100 --seed 1 --solver greedy
```

### Regenerating the GIFs

The GIFs are rendered from recordings of real games. Needs Python 3 with
Pillow, and ffmpeg.

```sh
./build/snake --size 10x10 --seed 3 --record /tmp/h.txt
python3 tools/make_gif.py /tmp/h.txt docs/hamiltonian.gif

./build/snake --solver onestep --size 10x10 --seed 4 --record /tmp/o.txt
python3 tools/make_gif.py /tmp/o.txt docs/onestep.gif --cell 20
```

## Layout

```
src/Game.*               rules: movement, growth, collisions, apple placement
src/Solver.h             solver interface
src/HamiltonianSolver.cpp  the guaranteed solver
src/GreedySolver.cpp     the greedy, safepath and onestep baselines
src/Terminal.*           ANSI rendering and raw keyboard input
src/main.cpp             command line: watch, play, benchmark, record
tests/test_solvers.cpp   cycle validity, game rules, "always wins" checks
tools/make_gif.py        turns a recording into a GIF
```

## History

Started in 2015 as an ncurses Snake with a recursive path-to-apple search.
That version never got working: the path search had no guard against
revisiting cells, and it didn't build on current compilers. It was rewritten
in 2026 around the Hamiltonian-cycle solver, keeping the original
check-the-tail-then-head-for-the-apple idea as the `onestep`, `greedy` and
`safepath` baselines.
