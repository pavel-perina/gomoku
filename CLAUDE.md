# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

Gomoku (Five in a Row) tournament system written in C++23. This is a header-only implementation featuring:
- A game server that manages matches and enforces rules
- AI bot players with configurable weights and minimax search
- Tournament system with ELO rating tracking
- Replay functionality for reviewing matches

## Build & Run

Build the project:
```bash
cmake -B build
cmake --build build
```

Run tournament (default: 5 games per side = 10 total games):
```bash
./build/gomoku
```

Run with custom game count:
```bash
./build/gomoku -n 10          # 10 games per side = 20 total
./build/gomoku -v             # Verbose output (show all game details)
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

3. **Common** (`common/`) - Shared components
   - `board.h`: 19x19 board representation and move history
   - `connection.h`: Message passing abstraction (LocalConnection for in-process)
   - `protocol.h`: Text-based message protocol (WELCOME, YOUR_TURN, OPPONENT, MOVE, etc.)

### Tournament System

`main.cpp` orchestrates tournaments:
- Creates paired connections (server ↔ bot) using LocalConnection
- Runs matches in separate threads (server thread + 2 bot threads)
- Tracks player statistics (wins/losses/draws) and ELO ratings
- Each player plays both colors to eliminate first-move advantage
- Generates replay files: `match_NNN_PlayerA_vs_PlayerB.txt`

### Bot Intelligence

Bot evaluation pipeline (`bot/` directory):
1. **Threat Detection** (`threats.h`) - Identifies tactical patterns (open four, closed four, open three, etc.)
2. **Position Evaluator** (`evaluator.h`) - Scores positions based on pattern weights
3. **Minimax Search** (`bot.h`) - Searches game tree with beam search pruning
4. **Weight Configuration** (`weights.h`) - Loads bot parameters from CSV files

Critical decision priority in bot's `think()` method:
1. Win immediately if possible
2. Block opponent's winning move
3. Evaluate candidates with threat-aware scoring
4. Perform minimax search on top candidates (limited by `beamWidth`)

### Bot Configuration

Each bot loads weights from a CSV file (e.g., `alice_weights.csv`, `bob_weights.csv`):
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
