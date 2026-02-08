# Gomoku

Five in a Row (piškorky) game with AI opponent. Written in C++23.

## Applications

| App | Description | Dependencies |
|-----|-------------|-------------|
| `gomoku_battle` | Bot vs bot tournament with ELO tracking | None (just threads) |
| `gomoku_cli` | Human vs bot in terminal | ncurses |
| `gomoku_sdl` | Human vs bot GUI | SDL3, ImGui (submodule) |

## Building

### Prerequisites

- CMake 3.20+
- C++23 compiler (GCC 13+, Clang 17+)
- ncurses development headers (for CLI app)
- SDL3 development headers (optional, for GUI app)

### Quick build (battle + CLI)

```bash
cmake -B build
cmake --build build
```

This builds `gomoku_battle` and `gomoku_cli`. SDL is **not** required.

Build type defaults to `RelWithDebInfo` (optimized + debug symbols). To override:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release        # fastest, no debug info
cmake -B build -DCMAKE_BUILD_TYPE=Debug           # no optimization, full debug
cmake -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo  # default: optimized + debug
```

### With SDL GUI

```bash
git submodule update --init          # fetch ImGui
cmake -B build -DBUILD_SDL=ON
cmake --build build
```

Requires SDL3 development package:
- Fedora: `sudo dnf install SDL3-devel`
- openSUSE: `sudo zypper install SDL3-devel`
- Ubuntu: build from source or use PPA (SDL3 is new)

### Build options

| Option | Default | Description |
|--------|---------|-------------|
| `BUILD_BATTLE` | `ON` | Bot vs bot tournament |
| `BUILD_CLI` | `ON` | ncurses human vs bot |
| `BUILD_SDL` | `OFF` | SDL3 + ImGui GUI |

Build only what you need:

```bash
cmake -B build -DBUILD_CLI=OFF                   # battle only (no ncurses needed)
cmake -B build -DBUILD_SDL=ON                     # all three
cmake -B build -DBUILD_CLI=OFF -DBUILD_SDL=ON     # battle + SDL (no ncurses needed)
```

### Emscripten (web build)

```bash
source /path/to/emsdk/emsdk_env.sh
git submodule update --init
emcmake cmake -B build-web -DBUILD_CLI=OFF -DBUILD_SDL=ON
cmake --build build-web
python3 -m http.server -d build-web 8080
# Open http://localhost:8080/gomoku_sdl.html
```

## Running

All apps should be run from the `build/` directory (weight CSV files are copied there).

### Battle (bot vs bot)

```bash
cd build
./source/apps/battle/gomoku_battle                # 5 games per side, 10 total
./source/apps/battle/gomoku_battle -n 20          # 20 games per side
./source/apps/battle/gomoku_battle -v             # verbose (show game details)
./source/apps/battle/gomoku_battle -1 alice_weights.csv -2 bob_weights.csv
./source/apps/battle/gomoku_battle --create-weights   # generate default CSV files
```

### CLI (human vs bot, ncurses)

```bash
cd build
./source/apps/cli/gomoku_cli                      # play as black
./source/apps/cli/gomoku_cli --white              # play as white
./source/apps/cli/gomoku_cli -b alice_weights.csv # choose bot weights
```

Controls: Arrow keys to move, Enter to place, Q to quit.

### SDL GUI (human vs bot)

```bash
cd build
./source/apps/sdl/gomoku_sdl
```

Controls: Arrow keys or mouse to move cursor, Enter or click to place, Esc to quit.
Click "New Game" to start or restart. No weight file needed (uses built-in defaults).

### Replay viewer

```bash
python3 replay_viewer.py <replay_file.txt> [delay_ms]
```

## Debugging coredumps

The default build type (`RelWithDebInfo`) includes debug symbols in optimized binaries, which is ideal for diagnosing crashes.

### 1. Enable core dumps

```bash
ulimit -c unlimited                       # allow core files in current shell
```

If your system uses `systemd-coredump` (Fedora, most modern distros):

```bash
coredumpctl list                          # list recent crashes
coredumpctl debug gomoku_sdl              # open last crash in gdb
```

### 2. Analyze with GDB

If you have a core file directly:

```bash
gdb ./build/source/apps/sdl/gomoku_sdl core
```

Or via systemd:

```bash
coredumpctl debug gomoku_sdl
```

Useful GDB commands once inside:

```
bt              # backtrace — shows the call stack at crash point
bt full         # backtrace with local variables
frame N         # switch to frame N in the backtrace
info threads    # list all threads (useful for multi-threaded crashes)
thread N        # switch to thread N
bt              # backtrace of that thread
print varname   # inspect a variable
```

### 3. Run with Address Sanitizer (catches more bugs)

```bash
cmake -B build-asan -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_CXX_FLAGS="-fsanitize=address -fno-omit-frame-pointer" \
    -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address" \
    -DBUILD_SDL=ON
cmake --build build-asan
./build-asan/source/apps/sdl/gomoku_sdl
```

ASan will print detailed use-after-free, buffer overflow, and leak reports to stderr.

## Bot weights

Each bot is configured via a CSV file. Default files are in `data/` and copied to the build directory.

Key parameters:
- `five`, `openFour`, `closedFour`, `openThree`, `closedThree`, `openTwo`, `closedTwo` — pattern scores
- `defenseFactor` — multiplier for opponent threat evaluation (>1.0 = more defensive)
- `maxDepth` — minimax search depth (4 is default, 5+ needs Release build)
- `beamWidth` — number of candidate moves per ply

Generate default weight files: `./gomoku_battle --create-weights`
