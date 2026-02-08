# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

Gomoku (Five in a Row) tournament system written in C++23. Header-only engine with three separate applications:
- **gomoku_battle** — Bot vs bot tournament with ELO tracking (no UI dependencies)
- **gomoku_cli** — ncurses-based human vs bot play
- **gomoku_sdl** — SDL3 + ImGui graphical interface (WIP, skeleton only)

## Directory Structure

```
gomoku/
├── CMakeLists.txt                    # Top-level: BUILD_BATTLE/BUILD_CLI/BUILD_SDL options
├── external/
│   └── imgui/                        # Git submodule (ocornut/imgui)
├── source/
│   ├── engine/                       # INTERFACE lib: gomoku_engine (header-only)
│   │   ├── CMakeLists.txt
│   │   ├── bot/                      # AI: bot.h, evaluator.h, threats.h, weights.h
│   │   ├── common/                   # Shared: board.h, connection.h, protocol.h, results.h
│   │   └── server/                   # Game server: server.h
│   └── apps/
│       ├── battle/                   # gomoku_battle: bot vs bot tournament
│       │   ├── CMakeLists.txt
│       │   └── main.cpp
│       ├── cli/                      # gomoku_cli: ncurses human vs bot
│       │   ├── CMakeLists.txt
│       │   ├── main.cpp
│       │   └── ncurses_player.h
│       └── sdl/                      # gomoku_sdl: SDL3 + ImGui GUI (WIP)
│           ├── CMakeLists.txt        # Compiles ImGui sources directly (no separate lib)
│           ├── main.cpp              # SDL3 callback architecture
│           └── sdl_player.h          # Placeholder
├── data/
│   ├── alice_weights.csv
│   ├── bob_weights.csv
│   └── default_weights.csv
├── replay_viewer.py
└── CLAUDE.md
```

## Build & Run

### Battle app (default, no UI dependencies):
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
cd build && ./source/apps/battle/gomoku_battle              # 5 games/side default
cd build && ./source/apps/battle/gomoku_battle -n 10        # 10 games per side
cd build && ./source/apps/battle/gomoku_battle -v            # Verbose output
cd build && ./source/apps/battle/gomoku_battle --create-weights  # Generate CSV files
```

### CLI app (requires ncurses):
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
cd build && ./source/apps/cli/gomoku_cli                    # Play as black
cd build && ./source/apps/cli/gomoku_cli --white            # Play as white
cd build && ./source/apps/cli/gomoku_cli -b alice_weights.csv  # Choose bot
```

### SDL app (requires SDL3, optional):
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_SDL=ON
cmake --build build
./build/source/apps/sdl/gomoku_sdl
```

### Emscripten web build (SDL only):
```bash
source /path/to/emsdk/emsdk_env.sh
emcmake cmake -B build-web -DCMAKE_BUILD_TYPE=Release -DBUILD_CLI=OFF -DBUILD_SDL=ON
cmake --build build-web
# Serve: python3 -m http.server -d build-web 8080
```

### Build options:
| Variable | Default | Effect |
|----------|---------|--------|
| `BUILD_BATTLE` | `ON` | Bot vs bot tournament. No UI deps. |
| `BUILD_CLI` | `ON` | ncurses human vs bot. Requires Curses. |
| `BUILD_SDL` | `OFF` | SDL3 GUI. Requires SDL3 (system or Emscripten). |

## Code Architecture

### Engine (header-only, `source/engine/`)

All game logic is in headers. The `gomoku_engine` CMake target is an INTERFACE library that provides include paths and propagates thread dependencies.

1. **Server** (`server/server.h`) — Game state authority, validates moves, detects wins, writes replays
2. **Bot** (`bot/bot.h`) — AI player with minimax + alpha-beta pruning
3. **Common** (`common/`) — Board, Connection abstraction, Protocol, ELO/results tracking

### Apps (`source/apps/`)

Each app has its own `main.cpp` and links `gomoku_engine`:

- **battle** — Headless bot vs bot. No UI dependency. Future home for Google Test and benchmarks.
- **cli** — ncurses player. Includes `ncurses_player.h` locally.
- **sdl** — SDL3 + ImGui. Compiles ImGui sources directly (no separate library). Uses SDL3 callback architecture (`SDL_AppInit`/`SDL_AppIterate`/`SDL_AppEvent`/`SDL_AppQuit`).

### Connection Protocol

All players (Bot, NcursesPlayer, future SdlPlayer) speak the same text-based protocol:
- Server → Player: `WELCOME BLACK|WHITE`, `YOUR_TURN`, `OPPONENT x y`, `GAME_OVER`, `ERROR`
- Player → Server: `MOVE x y`, `QUIT`

### Bot Intelligence

Bot evaluation pipeline:
1. **Threat Detection** (`threats.h`) — Identifies tactical patterns (five, open four, closed four, etc.)
2. **Position Evaluator** (`evaluator.h`) — Scores positions based on pattern weights
3. **Minimax Search** (`bot.h`) — Alpha-beta pruned with beam search
4. **Weight Configuration** (`weights.h`) — Loads from CSV files
5. **Randomization** (`bot.h`) — `std::mt19937` RNG for tie-breaking

**Hardcoded priorities** (in order):
1. Make five (win)
2. Block opponent's five
3. Create own open four (_XXXX_ — unstoppable)
4. Block opponent's open four creation
5. Block opponent's closed/split four

Everything else is weight-driven via minimax evaluation.

### Bot Configuration

CSV weight files in `data/`: `name`, pattern scores (`five`, `openFour`, `closedFour`, `openThree`, `closedThree`, `openTwo`, `closedTwo`), `defenseFactor`, `centerBonus`, `connectivityBonus`, `maxDepth`, `beamWidth`.

## Key Implementation Details

- Board: 19x19, (0,0) top-left
- Header-only engine — no compilation units beyond app main.cpp files
- Move generation: proximity heuristic (within 2 cells of existing stones)
- Candidate generation uses stack-allocated bitmask (no heap allocation)
- No global state: all game state flows through Connection messages
- ImGui submodule in `external/imgui/` — compiled as part of SDL app target

## Future Development Plans

- **SDL3 GUI** — Complete the SDL player implementation (board rendering, mouse/keyboard input)
- **Google Test** — Unit tests for pattern detection, threat detection, game logic (in battle app)
- **Genetic Algorithm** — Weight optimization for bot intelligence
- **Space Awareness** — Don't score patterns in lines too short to reach five
- **Pattern Detection Improvements** — Verify no double-counting, better threat recognition
- **gRPC integration** — Network play support

**Session History:**
- See `2026-02-05-summary.txt` for initial development log
- See `2026-02-07-summary.txt` for v1.0 release session
