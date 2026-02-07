# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

Gomoku (Five in a Row) tournament system written in C++23. This is a header-only implementation featuring:
- A game server that manages matches and enforces rules
- AI bot players with configurable weights and minimax search
- Tournament system with ELO rating tracking
- ncurses-based human vs bot play mode
- Replay functionality for reviewing matches

## Build & Run

Build the project (Release mode recommended for 10x speedup):
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Debug build (slower, useful for development):
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

Run (subcommand architecture):
```bash
./build/gomoku                          # Show usage
./build/gomoku battle                   # Bot vs bot tournament (default: 5 games/side)
./build/gomoku battle -n 10             # 10 games per side = 20 total
./build/gomoku battle -v                # Verbose output (show all game details)
./build/gomoku battle -1 alice_weights.csv -2 bob_weights.csv
./build/gomoku play                     # Human vs bot (ncurses), play as black
./build/gomoku play --white             # Play as white
./build/gomoku play -b alice_weights.csv  # Choose bot opponent weights
./build/gomoku --create-weights         # Generate default CSV files
```

View a replay:
```bash
python replay_viewer.py match_005_Bob_vs_Alice.txt [delay_ms]
```

## Code Architecture

### Three-Component Design

The codebase is structured around three main components that interact via the connection protocol:

1. **Server** (`server/server.h`) - Game state authority
   - Validates moves and enforces rules
   - Detects win conditions (5 in a row)
   - Manages game flow and turn order
   - Writes replay files

2. **Bot** (`bot/bot.h`) - AI player implementation
   - Receives game state updates via protocol messages
   - Uses minimax search with alpha-beta pruning
   - Evaluates positions using threat detection and pattern recognition
   - Configurable via CSV weight files

3. **Human Player** (`client/ncurses_player.h`) - ncurses-based human interface
   - Speaks the same Connection/protocol as Bot
   - Receive thread + main thread (ncurses) architecture
   - Arrow keys to move cursor, Enter to place, Q to quit
   - Color-coded pieces and last-move highlight

4. **Common** (`common/`) - Shared components
   - `board.h`: 19x19 board representation and move history
   - `connection.h`: Message passing abstraction (LocalConnection for in-process)
   - `protocol.h`: Text-based message protocol (WELCOME, YOUR_TURN, OPPONENT, MOVE, etc.)
   - `results.h`: ELO rating system and player statistics tracking

### Subcommand Architecture

`main.cpp` provides two subcommands:

- **`battle`** — Bot vs bot tournament
  - Creates paired connections (server ↔ bot) using LocalConnection
  - Runs matches in separate threads (server thread + 2 bot threads)
  - Tracks player statistics via `common/results.h` (wins/losses/draws/ELO)
  - Each player plays both colors to eliminate first-move advantage
  - Player names loaded from CSV `name` field
  - Generates replay files: `match_NNN_PlayerA_vs_PlayerB.txt`

- **`play`** — Human vs bot (ncurses)
  - Wires Server + Bot + NcursesPlayer via LocalConnection pairs
  - NcursesPlayer runs in main thread (ncurses requirement)
  - Server and bot run in background threads with cout redirected to /dev/null
  - Human can play as black (default) or white (`--white`)

### Bot Intelligence

Bot evaluation pipeline (`bot/` directory):
1. **Threat Detection** (`threats.h`) - Identifies tactical patterns (five, open four, closed four, split four, open three, etc.)
2. **Position Evaluator** (`evaluator.h`) - Scores positions based on pattern weights and positional factors
3. **Minimax Search** (`bot.h`) - Alpha-beta pruned minimax with beam search to limit breadth
4. **Weight Configuration** (`weights.h`) - Loads bot parameters from CSV files
5. **Randomization** (`bot.h`) - Uses `std::mt19937` RNG for tie-breaking to create game variety

**Bot Decision-Making Priority** (`think()` method):

*Hardcoded Absolute Priorities (must-do moves):*
1. **Make five** - Complete 5 in a row (immediate win)
2. **Block opponent's five** - Block opponent's immediate winning move
3. **Create own open four** - _XXXX_ is unstoppable (opponent can't block both ends)
4. **Block opponent's open four creation** - Must prevent _XXXX_ from being formed
5. **Block opponent's closed/split four** - Block XXXX_ or XXX_X patterns (opponent wins next turn if not blocked)

*Weight-Driven Decisions (everything else emerges from evaluation + minimax):*
- Creating forks (double open three or closed four + open three) - detected as winning combinations
- Blocking opponent's threats - weighted by pattern score × defenseFactor
- Split three patterns (XX_X) - detected as BrokenThree, scored near open three value
- Positional play - center bonus, connectivity bonus
- All decisions come from minimax evaluation using configured weights

**Key Tactical Features**:
- Detects and blocks "open four" threats (_XXXX_) which are winning because opponent cannot block both ends
- Handles split patterns (e.g., XX_X counts as 4 stones with a gap)
- Random tie-breaking: adds small noise to scores and randomly selects among moves within 0.1 score
- Opening variation: first move plays center ±1 cell randomly

**Current Strengths** (as of 2026-02-07):
- Games are varied and decisive (proper randomization, fewer draws)
- Strong offensive play: creates open fours and forks proactively
- Strong defensive play: correctly prioritizes blocking by threat severity
- Fork detection: double open three and closed-four + open-three combinations
- Split/broken three patterns properly detected and valued
- Human-tested via ncurses play mode — hard to beat
- Weight-driven architecture enables optimization

**Known Limitations**:
- **Shallow search**: Depth 4 minimax limits strategic planning (depth 5+ too slow without Release build)
- **Clustering behavior**: Candidate generation only within 2 cells of existing stones
- **No space awareness**: Patterns in lines too short for five are still scored
- **Possible double-counting**: Pattern detection may count overlapping patterns
- **No opening book**: No knowledge of standard Gomoku opening patterns

**To Improve**:
- Add space awareness (ignore threats in lines that can never reach 5)
- Widen candidate generation or use smarter heuristics
- Use genetic algorithm or other optimization for weight tuning
- Increase maxDepth with Release build (-DCMAKE_BUILD_TYPE=Release)

### Bot Configuration

Each bot loads weights from a CSV file (e.g., `alice_weights.csv`, `bob_weights.csv`):
- `name` — Player name (string, used in tournament output and replay filenames)
- Pattern scores: `five`, `openFour`, `closedFour`, `openThree`, `closedThree`, `openTwo`, `closedTwo`
- Strategy: `defenseFactor` (0.0-2.0, higher = more defensive)
- Positional: `centerBonus`, `connectivityBonus`
- Search: `maxDepth` (plies), `beamWidth` (candidate move limit)

Create default weight files:
```bash
./build/gomoku --create-weights
```

## Key Implementation Details

- Board coordinates: (0,0) is top-left, (18,18) is bottom-right
- Protocol is text-based for easy debugging and replay parsing
- Move generation uses proximity heuristic (within 2 cells of existing stones)
- Minimax forced response: when opponent has winning threat, only blocking moves are considered
- No global state: all game state flows through Connection messages or is local to Board objects
- Weight architecture: Only ratios matter, `five` is fixed reference point
- Randomness: Uses `std::mt19937` with random_device seeding for game variety

## Future Development Plans

**Planned Features:**
- **gRPC integration** - Network play support
- **Google Test** - Unit tests for pattern detection, threat detection, game logic
- **SDL3 GUI** - Graphical interface (ncurses play mode already exists for terminal)
- **Genetic Algorithm** - Weight optimization for bot intelligence
  - Alternative: Simplex optimization (implementation available in `/home/dev/simplex/`)
  - Challenge: Noisy objective function, self-play problem, ~200-500 games per evaluation needed
  - Fix some weights (five, openFour), optimize remaining ~10 parameters
- **Space Awareness** - Don't score patterns in lines too short to ever reach five
- **Pattern Detection Improvements** - Verify no double-counting, better threat recognition

**Session History:**
- See `2026-02-05-summary.txt` for initial development log
- See `2026-02-07-summary.txt` for v1.0 release session
