#pragma once

#include <array>
#include <vector>
#include <optional>
#include <string>
#include <cstdint>

namespace Gomoku {

constexpr int BOARD_SIZE = 19;
constexpr int BOARD_CELLS = BOARD_SIZE * BOARD_SIZE;

enum class Cell : uint8_t {
    Empty = 0,
    Black = 1,
    White = 2
};

enum class GameResult {
    Ongoing,
    BlackWins,
    WhiteWins,
    Draw
};

struct Position {
    int x;
    int y;
    
    bool isValid() const {
        return x >= 0 && x < BOARD_SIZE && y >= 0 && y < BOARD_SIZE;
    }
    
    int toIndex() const {
        return x + y * BOARD_SIZE;
    }
    
    static Position fromIndex(int idx) {
        return {idx % BOARD_SIZE, idx / BOARD_SIZE};
    }
    
    bool operator==(const Position& other) const {
        return x == other.x && y == other.y;
    }
    
    std::string toString() const {
        return std::to_string(x) + " " + std::to_string(y);
    }
    
    static std::optional<Position> parse(const std::string& s) {
        int px, py;
        if (sscanf(s.c_str(), "%d %d", &px, &py) == 2) {
            Position p{px, py};
            if (p.isValid()) return p;
        }
        return std::nullopt;
    }
};

struct WinLine {
    Position start;
    Position end;
};

class Board {
public:
    Board() {
        m_cells.fill(Cell::Empty);
        m_blackTurn = true;
        m_moveCount = 0;
    }
    
    Cell at(Position p) const {
        if (!p.isValid()) return Cell::Empty;
        return m_cells[p.toIndex()];
    }
    
    Cell at(int x, int y) const {
        return at({x, y});
    }
    
    bool isEmpty(Position p) const {
        return at(p) == Cell::Empty;
    }
    
    bool isBlackTurn() const { return m_blackTurn; }
    Cell currentPlayer() const { return m_blackTurn ? Cell::Black : Cell::White; }
    int moveCount() const { return m_moveCount; }
    const std::vector<Position>& history() const { return m_history; }
    
    bool isValidMove(Position p) const {
        return p.isValid() && isEmpty(p);
    }
    
    bool applyMove(Position p) {
        if (!isValidMove(p)) return false;
        
        m_cells[p.toIndex()] = currentPlayer();
        m_history.push_back(p);
        m_moveCount++;
        m_blackTurn = !m_blackTurn;
        return true;
    }
    
    GameResult checkResult() const {
        if (m_history.empty()) return GameResult::Ongoing;
        
        Position last = m_history.back();
        Cell player = at(last);
        
        if (checkWinAt(last, player)) {
            return player == Cell::Black ? GameResult::BlackWins : GameResult::WhiteWins;
        }
        
        if (m_moveCount >= BOARD_CELLS) {
            return GameResult::Draw;
        }
        
        return GameResult::Ongoing;
    }
    
    std::optional<WinLine> findWinLine() const {
        if (m_history.empty()) return std::nullopt;
        
        Position last = m_history.back();
        Cell player = at(last);
        
        // Directions: horizontal, vertical, diagonal, anti-diagonal
        constexpr int dx[] = {1, 0, 1, 1};
        constexpr int dy[] = {0, 1, 1, -1};
        
        for (int dir = 0; dir < 4; dir++) {
            int count = 1;
            Position start = last;
            Position end = last;
            
            // Count forward
            for (int i = 1; i < 5; i++) {
                Position p{last.x + dx[dir] * i, last.y + dy[dir] * i};
                if (at(p) == player) {
                    count++;
                    end = p;
                } else break;
            }
            
            // Count backward
            for (int i = 1; i < 5; i++) {
                Position p{last.x - dx[dir] * i, last.y - dy[dir] * i};
                if (at(p) == player) {
                    count++;
                    start = p;
                } else break;
            }
            
            if (count >= 5) {
                return WinLine{start, end};
            }
        }
        
        return std::nullopt;
    }
    
    void reset() {
        m_cells.fill(Cell::Empty);
        m_history.clear();
        m_blackTurn = true;
        m_moveCount = 0;
    }

private:
    bool checkWinAt(Position pos, Cell player) const {
        constexpr int dx[] = {1, 0, 1, 1};
        constexpr int dy[] = {0, 1, 1, -1};
        
        for (int dir = 0; dir < 4; dir++) {
            int count = 1;
            
            for (int i = 1; i < 5; i++) {
                Position p{pos.x + dx[dir] * i, pos.y + dy[dir] * i};
                if (at(p) == player) count++;
                else break;
            }
            
            for (int i = 1; i < 5; i++) {
                Position p{pos.x - dx[dir] * i, pos.y - dy[dir] * i};
                if (at(p) == player) count++;
                else break;
            }
            
            if (count >= 5) return true;
        }
        
        return false;
    }
    
    std::array<Cell, BOARD_CELLS> m_cells;
    std::vector<Position> m_history;
    bool m_blackTurn;
    int m_moveCount;
};

} // namespace Gomoku
