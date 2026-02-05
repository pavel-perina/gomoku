#pragma once

#include "../common/board.h"
#include "weights.h"
#include <array>
#include <cmath>

namespace Gomoku {

class Evaluator {
public:
    explicit Evaluator(const BotWeights& weights) : m_weights(&weights) {}
    
    void setWeights(const BotWeights& weights) { m_weights = &weights; }
    
    // Returns score from perspective of player (positive = good for player)
    float evaluate(const Board& board, Cell player) const {
        float myScore = 0.0f;
        float oppScore = 0.0f;
        
        // Scan all lines
        scanAllLines(board, player, myScore, oppScore);
        
        // Apply defense factor
        float score = myScore - oppScore * m_weights->defenseFactor;
        
        // Add positional bonuses
        score += evaluatePosition(board, player);
        
        return score;
    }
    
    // Quick evaluation of a single move (used for move ordering)
    float evaluateMove(const Board& board, Position pos, Cell player) const {
        float score = 0.0f;
        Cell opponent = (player == Cell::Black) ? Cell::White : Cell::Black;
        
        // Center distance bonus
        float dx = pos.x - BOARD_SIZE / 2.0f;
        float dy = pos.y - BOARD_SIZE / 2.0f;
        float centerDist = std::sqrt(dx * dx + dy * dy);
        score += (BOARD_SIZE - centerDist) * m_weights->centerBonus * 0.1f;
        
        // Count adjacent friendly stones
        for (int ddx = -1; ddx <= 1; ddx++) {
            for (int ddy = -1; ddy <= 1; ddy++) {
                if (ddx == 0 && ddy == 0) continue;
                if (board.at(pos.x + ddx, pos.y + ddy) == player) {
                    score += m_weights->connectivityBonus;
                }
            }
        }
        
        // Evaluate patterns through this position
        score += evaluatePatternsThroughPos(board, pos, player);
        score += evaluatePatternsThroughPos(board, pos, opponent) * m_weights->defenseFactor * 0.5f;
        
        return score;
    }

private:
    void scanAllLines(const Board& board, Cell player, float& myScore, float& oppScore) const {
        Cell opponent = (player == Cell::Black) ? Cell::White : Cell::Black;
        
        // Horizontal lines
        for (int y = 0; y < BOARD_SIZE; y++) {
            scanLine(board, 0, y, 1, 0, player, opponent, myScore, oppScore);
        }
        
        // Vertical lines
        for (int x = 0; x < BOARD_SIZE; x++) {
            scanLine(board, x, 0, 0, 1, player, opponent, myScore, oppScore);
        }
        
        // Diagonals (top-left to bottom-right)
        for (int x = 0; x < BOARD_SIZE; x++) {
            scanLine(board, x, 0, 1, 1, player, opponent, myScore, oppScore);
        }
        for (int y = 1; y < BOARD_SIZE; y++) {
            scanLine(board, 0, y, 1, 1, player, opponent, myScore, oppScore);
        }
        
        // Anti-diagonals (top-right to bottom-left)
        for (int x = 0; x < BOARD_SIZE; x++) {
            scanLine(board, x, 0, -1, 1, player, opponent, myScore, oppScore);
        }
        for (int y = 1; y < BOARD_SIZE; y++) {
            scanLine(board, BOARD_SIZE - 1, y, -1, 1, player, opponent, myScore, oppScore);
        }
    }
    
    void scanLine(const Board& board, int startX, int startY, int dx, int dy,
                  Cell player, Cell opponent, float& myScore, float& oppScore) const {
        // Extract line into array for easier pattern matching
        std::array<Cell, BOARD_SIZE> line;
        int len = 0;
        
        int x = startX, y = startY;
        while (x >= 0 && x < BOARD_SIZE && y >= 0 && y < BOARD_SIZE) {
            line[len++] = board.at(x, y);
            x += dx;
            y += dy;
        }
        
        if (len < 5) return;
        
        // Scan for patterns using sliding window
        for (int i = 0; i <= len - 5; i++) {
            analyzeWindow(line.data() + i, std::min(5, len - i), player, opponent, myScore, oppScore);
        }
    }
    
    void analyzeWindow(const Cell* cells, int len, Cell player, Cell opponent,
                       float& myScore, float& oppScore) const {
        // Count player and opponent stones in window of 5
        int playerCount = 0;
        int opponentCount = 0;
        
        for (int i = 0; i < 5 && i < len; i++) {
            if (cells[i] == player) playerCount++;
            else if (cells[i] == opponent) opponentCount++;
        }
        
        // If both have stones, no threat possible in this window
        if (playerCount > 0 && opponentCount > 0) return;
        
        // Score based on count
        if (playerCount > 0) {
            myScore += scoreForCount(playerCount, len >= 5);
        }
        if (opponentCount > 0) {
            oppScore += scoreForCount(opponentCount, len >= 5);
        }
    }
    
    float scoreForCount(int count, bool hasSpace) const {
        if (!hasSpace) return 0.0f;
        
        switch (count) {
            case 5: return m_weights->five;
            case 4: return m_weights->closedFour;  // Simplified - not checking open/closed
            case 3: return m_weights->closedThree;
            case 2: return m_weights->closedTwo;
            default: return 0.0f;
        }
    }
    
    float evaluatePosition(const Board& board, Cell player) const {
        float score = 0.0f;
        
        for (int y = 0; y < BOARD_SIZE; y++) {
            for (int x = 0; x < BOARD_SIZE; x++) {
                if (board.at(x, y) == player) {
                    // Center bonus
                    float pdx = x - BOARD_SIZE / 2.0f;
                    float pdy = y - BOARD_SIZE / 2.0f;
                    float dist = std::sqrt(pdx * pdx + pdy * pdy);
                    score += (BOARD_SIZE / 2.0f - dist) * m_weights->centerBonus * 0.01f;
                }
            }
        }
        
        return score;
    }
    
    float evaluatePatternsThroughPos(const Board& board, Position pos, Cell player) const {
        float score = 0.0f;
        
        // Check all 4 directions through this position
        constexpr int dx[] = {1, 0, 1, 1};
        constexpr int dy[] = {0, 1, 1, -1};
        
        for (int dir = 0; dir < 4; dir++) {
            int count = 1;  // Count this position as if player placed here
            int openEnds = 0;
            
            // Forward
            for (int i = 1; i < 5; i++) {
                Cell c = board.at(pos.x + dx[dir] * i, pos.y + dy[dir] * i);
                if (c == player) count++;
                else if (c == Cell::Empty) { openEnds++; break; }
                else { break; }
            }
            
            // Backward
            for (int i = 1; i < 5; i++) {
                Cell c = board.at(pos.x - dx[dir] * i, pos.y - dy[dir] * i);
                if (c == player) count++;
                else if (c == Cell::Empty) { openEnds++; break; }
                else { break; }
            }
            
            // Score based on pattern
            if (count >= 5) score += m_weights->five;
            else if (count == 4) {
                score += (openEnds == 2) ? m_weights->openFour : m_weights->closedFour;
            }
            else if (count == 3) {
                score += (openEnds == 2) ? m_weights->openThree : m_weights->closedThree;
            }
            else if (count == 2) {
                score += (openEnds == 2) ? m_weights->openTwo : m_weights->closedTwo;
            }
        }
        
        return score;
    }
    
    const BotWeights* m_weights;
};

} // namespace Gomoku
