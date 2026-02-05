#!/usr/bin/env python3
"""
Gomoku replay viewer - visualizes game replays in terminal using ANSI escape sequences.
Usage: python replay_viewer.py <replay_file> [delay_ms]
"""

import sys
import time

BOARD_SIZE = 19

# ANSI escape sequences
CLEAR_SCREEN = "\033[2J"
MOVE_CURSOR = "\033[{};{}H"  # row, col (1-indexed)
RESET = "\033[0m"
BOLD = "\033[1m"
BLACK_PIECE = "\033[1;34mX\033[0m"  # Bold blue X
WHITE_PIECE = "\033[1;31mO\033[0m"  # Bold red O
HIGHLIGHT = "\033[1;33m"  # Yellow for last move
DIM = "\033[2m"


def parse_replay(filename: str) -> tuple[str, list[tuple[str, int, int]]]:
    """Parse replay file, return (result, list of (color, x, y))."""
    moves = []
    result = "UNKNOWN"
    
    with open(filename, 'r') as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            if line.startswith("# Result:"):
                result = line.split(":", 1)[1].strip()
            elif line[0].isdigit():
                parts = line.split()
                if len(parts) >= 4:
                    # Format: move_num color x y
                    color = parts[1]
                    x = int(parts[2])
                    y = int(parts[3])
                    moves.append((color, x, y))
    
    return result, moves


def draw_board(board: list[list[str]], last_move: tuple[int, int] | None, move_num: int, result: str):
    """Draw the board using ANSI escape sequences."""
    # Move cursor to top-left
    print(MOVE_CURSOR.format(1, 1), end="")
    
    # Header
    print(f"{BOLD}Gomoku Replay{RESET} - Move {move_num}")
    print()
    
    # Column numbers
    print("   ", end="")
    for x in range(BOARD_SIZE):
        print(f"{x:2} ", end="")
    print()
    
    # Board rows
    for y in range(BOARD_SIZE):
        print(f"{y:2} ", end="")
        for x in range(BOARD_SIZE):
            cell = board[y][x]
            is_last = last_move and last_move[0] == x and last_move[1] == y
            
            if cell == '.':
                print(f"{DIM} . {RESET}", end="")
            elif cell == 'X':
                if is_last:
                    print(f"{HIGHLIGHT}[X]{RESET}", end="")
                else:
                    print(f" {BLACK_PIECE} ", end="")
            elif cell == 'O':
                if is_last:
                    print(f"{HIGHLIGHT}[O]{RESET}", end="")
                else:
                    print(f" {WHITE_PIECE} ", end="")
        print()
    
    print()
    print(f"Result: {BOLD}{result}{RESET}" if move_num > 0 else "")
    print()
    print(f"{DIM}Press Ctrl+C to exit{RESET}")


def main():
    if len(sys.argv) < 2:
        print(f"Usage: {sys.argv[0]} <replay_file> [delay_ms]")
        print(f"  delay_ms: delay between moves in milliseconds (default: 1500)")
        sys.exit(1)
    
    filename = sys.argv[1]
    delay_ms = int(sys.argv[2]) if len(sys.argv) > 2 else 1500
    delay_sec = delay_ms / 1000.0
    
    try:
        result, moves = parse_replay(filename)
    except FileNotFoundError:
        print(f"Error: File '{filename}' not found")
        sys.exit(1)
    except Exception as e:
        print(f"Error parsing replay: {e}")
        sys.exit(1)
    
    # Initialize empty board
    board = [['.' for _ in range(BOARD_SIZE)] for _ in range(BOARD_SIZE)]
    
    # Clear screen and hide cursor
    print("\033[?25l", end="")  # Hide cursor
    print(CLEAR_SCREEN, end="")
    
    try:
        # Draw initial empty board
        draw_board(board, None, 0, result)
        time.sleep(delay_sec)
        
        # Replay moves
        for i, (color, x, y) in enumerate(moves):
            piece = 'X' if color == 'B' else 'O'
            board[y][x] = piece
            draw_board(board, (x, y), i + 1, result)
            
            # Don't wait after last move
            if i < len(moves) - 1:
                time.sleep(delay_sec)
        
        # Final pause to see the result
        time.sleep(delay_sec * 2)
        
    except KeyboardInterrupt:
        pass
    finally:
        # Show cursor again and move to bottom
        print(f"\033[{BOARD_SIZE + 8};1H", end="")
        print("\033[?25h", end="")  # Show cursor
        print()


if __name__ == "__main__":
    main()
