#pragma once

#include "../common/board.h"
#include "weights.h"
#include <array>
#include <cmath>

namespace Gomoku {

// Pattern types found in a line
struct LinePatterns {
    int fives = 0;          // XXXXX - won
    int openFours = 0;      // _XXXX_ - wins next turn
    int closedFours = 0;    // OXXXX_ or _XXXXO or X_XXX etc - one move to win
    int openThrees = 0;     // _XXX_ - becomes open four
    int closedThrees = 0;   // OXXX_ - becomes closed four
    int openTwos = 0;       // _XX_ - potential
    
    void add(const LinePatterns& other) {
        fives += other.fives;
        openFours += other.openFours;
        closedFours += other.closedFours;
        openThrees += other.openThrees;
        closedThrees += other.closedThrees;
        openTwos += other.openTwos;
    }
};

class Evaluator {
public:
    explicit Evaluator(const BotWeights& weights) : m_weights(&weights) {}
    
    void setWeights(const BotWeights& weights) { m_weights = &weights; }
    
    // Evaluate board from player's perspective
    float evaluate(const Board& board, Cell player) const {
        Cell opponent = (player == Cell::Black) ? Cell::White : Cell::Black;
        
        LinePatterns myPatterns = countAllPatterns(board, player);
        LinePatterns oppPatterns = countAllPatterns(board, opponent);
        
        // Immediate wins/losses
        if (myPatterns.fives > 0) return m_weights->five;
        if (oppPatterns.fives > 0) return -m_weights->five;
        
        // Open four is unstoppable
        if (myPatterns.openFours > 0) return m_weights->five * 0.9f;
        if (oppPatterns.openFours > 0) return -m_weights->five * 0.9f;
        
        // Double threats (two closed fours, closed four + open three, or two open threes)
        int myDoubleThreat = (myPatterns.closedFours >= 2) ||
                            (myPatterns.closedFours >= 1 && myPatterns.openThrees >= 1) ||
                            (myPatterns.openThrees >= 2);
        int oppDoubleThreat = (oppPatterns.closedFours >= 2) ||
                             (oppPatterns.closedFours >= 1 && oppPatterns.openThrees >= 1) ||
                             (oppPatterns.openThrees >= 2);
        
        if (myDoubleThreat && !oppDoubleThreat) return m_weights->five * 0.8f;
        if (oppDoubleThreat && !myDoubleThreat) return -m_weights->five * 0.8f;
        
        // Regular scoring
        float score = 0.0f;
        
        // My patterns (offensive)
        score += myPatterns.closedFours * m_weights->closedFour;
        score += myPatterns.openThrees * m_weights->openThree;
        score += myPatterns.closedThrees * m_weights->closedThree;
        score += myPatterns.openTwos * m_weights->openTwo;
        
        // Opponent patterns (defensive) - weighted by defense factor
        score -= oppPatterns.closedFours * m_weights->closedFour * m_weights->defenseFactor;
        score -= oppPatterns.openThrees * m_weights->openThree * m_weights->defenseFactor;
        score -= oppPatterns.closedThrees * m_weights->closedThree * m_weights->defenseFactor;
        score -= oppPatterns.openTwos * m_weights->openTwo * m_weights->defenseFactor;
        
        // Positional bonus (small)
        score += evaluatePosition(board, player) * 0.01f;
        
        return score;
    }
    
    // Evaluate a specific move - what patterns does it create/block?
    float evaluateMove(const Board& board, Position pos, Cell player) const {
        if (!board.isEmpty(pos)) return -1e9f;
        
        Cell opponent = (player == Cell::Black) ? Cell::White : Cell::Black;
        float score = 0.0f;
        
        // Check all 4 directions through this position
        constexpr int dx[] = {1, 0, 1, 1};
        constexpr int dy[] = {0, 1, 1, -1};
        
        int myClosedFours = 0;
        int myOpenThrees = 0;
        int oppClosedFours = 0;
        int oppOpenThrees = 0;
        
        for (int dir = 0; dir < 4; dir++) {
            // What pattern do WE create by playing here?
            auto [myCount, myOpenEnds] = countLineThrough(board, pos, dx[dir], dy[dir], player);
            
            // What pattern does OPPONENT have that we block?
            auto [oppCount, oppOpenEnds] = countLineThrough(board, pos, dx[dir], dy[dir], opponent);
            
            // Score our offensive potential
            score += scorePattern(myCount, myOpenEnds);
            
            // Track threat creation
            if (myCount >= 4) myClosedFours++;
            else if (myCount == 3 && myOpenEnds == 2) myOpenThrees++;
            
            // Score defensive value (blocking opponent)
            float blockValue = scorePattern(oppCount, oppOpenEnds) * m_weights->defenseFactor;
            score += blockValue;
            
            // Track what we're blocking
            if (oppCount >= 4) oppClosedFours++;
            else if (oppCount == 3 && oppOpenEnds == 2) oppOpenThrees++;
        }
        
        // Bonus for creating double threats (forks)
        if (myClosedFours >= 2 || (myClosedFours >= 1 && myOpenThrees >= 1) || myOpenThrees >= 2) {
            score += m_weights->openFour;
        }

        // Bonus for blocking double threats
        if (oppClosedFours >= 2 || (oppClosedFours >= 1 && oppOpenThrees >= 1) || oppOpenThrees >= 2) {
            score += m_weights->openFour * 0.5f;
        }
        
        // Small positional bonus
        float cx = pos.x - BOARD_SIZE / 2.0f;
        float cy = pos.y - BOARD_SIZE / 2.0f;
        float dist = std::sqrt(cx * cx + cy * cy);
        score += (BOARD_SIZE / 2.0f - dist) * m_weights->centerBonus * 0.1f;
        
        return score;
    }

private:
    // Count stones and open ends in a line through pos
    // Handles split patterns with one gap (e.g., XX_X counts as 4)
    std::pair<int, int> countLineThrough(const Board& board, Position pos,
                                          int dx, int dy, Cell player) const {
        int count = 1;  // The position itself
        int openEnds = 0;

        // Count in one direction with gap support
        auto countDirection = [&](int dir) -> int {
            int stones = 0;
            bool seenGap = false;
            int i = 1;

            while (i <= 5) {
                Position p{pos.x + dx * i * dir, pos.y + dy * i * dir};
                Cell c = board.at(p);

                if (c == player) {
                    stones++;
                    i++;
                } else if (c == Cell::Empty) {
                    if (!seenGap && stones > 0 && i < 5) {
                        // First gap after stones - peek ahead
                        Position p2{pos.x + dx * (i + 1) * dir, pos.y + dy * (i + 1) * dir};
                        if (board.at(p2) == player) {
                            // Stone after gap - count through gap
                            seenGap = true;
                            i++;  // Skip the gap position
                            continue;
                        }
                    }
                    // Empty cell marks open end
                    if (stones > 0 || i == 1) {
                        openEnds++;
                    }
                    break;
                } else {
                    // Opponent stone or edge - blocked, not open
                    break;
                }
            }

            return stones;
        };

        count += countDirection(1);   // Forward
        count += countDirection(-1);  // Backward

        return {count, openEnds};
    }
    
    float scorePattern(int count, int openEnds) const {
        if (count >= 5) return m_weights->five;
        
        if (count == 4) {
            if (openEnds >= 2) return m_weights->openFour;
            if (openEnds == 1) return m_weights->closedFour;
            return m_weights->closedFour * 0.5f;  // Blocked both ends but still threat
        }
        
        if (count == 3) {
            if (openEnds >= 2) return m_weights->openThree;
            if (openEnds == 1) return m_weights->closedThree;
            return 0.0f;  // Blocked, no value
        }
        
        if (count == 2) {
            if (openEnds >= 2) return m_weights->openTwo;
            if (openEnds == 1) return m_weights->closedTwo;
            return 0.0f;
        }
        
        return 0.0f;
    }
    
    LinePatterns countAllPatterns(const Board& board, Cell player) const {
        LinePatterns patterns;
        Cell opponent = (player == Cell::Black) ? Cell::White : Cell::Black;
        
        // Scan all lines on the board
        // Horizontal
        for (int y = 0; y < BOARD_SIZE; y++) {
            patterns.add(scanLine(board, 0, y, 1, 0, player, opponent));
        }
        // Vertical
        for (int x = 0; x < BOARD_SIZE; x++) {
            patterns.add(scanLine(board, x, 0, 0, 1, player, opponent));
        }
        // Diagonal (top-left to bottom-right)
        for (int x = 0; x < BOARD_SIZE; x++) {
            patterns.add(scanLine(board, x, 0, 1, 1, player, opponent));
        }
        for (int y = 1; y < BOARD_SIZE; y++) {
            patterns.add(scanLine(board, 0, y, 1, 1, player, opponent));
        }
        // Anti-diagonal
        for (int x = 0; x < BOARD_SIZE; x++) {
            patterns.add(scanLine(board, x, 0, -1, 1, player, opponent));
        }
        for (int y = 1; y < BOARD_SIZE; y++) {
            patterns.add(scanLine(board, BOARD_SIZE - 1, y, -1, 1, player, opponent));
        }
        
        return patterns;
    }
    
    LinePatterns scanLine(const Board& board, int startX, int startY,
                          int dx, int dy, Cell player, Cell opponent) const {
        LinePatterns patterns;
        
        // Build array of cells in this line
        std::array<Cell, BOARD_SIZE> line;
        int len = 0;
        int x = startX, y = startY;
        while (x >= 0 && x < BOARD_SIZE && y >= 0 && y < BOARD_SIZE && len < BOARD_SIZE) {
            line[len++] = board.at(x, y);
            x += dx;
            y += dy;
        }
        
        if (len < 5) return patterns;
        
        // Scan with sliding window, looking for patterns
        int i = 0;
        while (i < len) {
            // Skip empty and opponent cells
            if (line[i] != player) {
                i++;
                continue;
            }
            
            // Found a player stone - count the pattern
            int count = 0;
            int gaps = 0;
            int start = i;
            
            // Count consecutive (with up to 1 gap) player stones
            bool inGap = false;
            int end = i;
            for (int j = i; j < len && j < i + 6; j++) {
                if (line[j] == player) {
                    count++;
                    end = j;
                    inGap = false;
                } else if (line[j] == Cell::Empty && !inGap && count > 0) {
                    // Only count as gap if a player stone follows (split pattern)
                    if (j + 1 < len && j + 1 < i + 6 && line[j + 1] == player) {
                        gaps++;
                        inGap = true;
                        if (gaps > 1) break;
                    } else {
                        break;  // Open end, not a gap
                    }
                } else if (line[j] == opponent) {
                    break;
                } else if (inGap && line[j] == Cell::Empty) {
                    break;  // Two gaps
                }
            }
            
            if (count < 2) {
                i++;
                continue;
            }
            
            // Check open ends
            int openEnds = 0;
            if (start > 0 && line[start - 1] == Cell::Empty) openEnds++;
            if (end < len - 1 && line[end + 1] == Cell::Empty) openEnds++;
            
            // Categorize pattern
            if (count >= 5) patterns.fives++;
            else if (count == 4) {
                if (openEnds == 2 && gaps == 0) patterns.openFours++;
                else patterns.closedFours++;
            }
            else if (count == 3) {
                if (openEnds == 2 && gaps == 0) patterns.openThrees++;
                else if (openEnds >= 1) patterns.closedThrees++;
            }
            else if (count == 2 && openEnds == 2 && gaps == 0) {
                patterns.openTwos++;
            }
            
            // Move past this pattern
            i = end + 1;
        }
        
        return patterns;
    }
    
    float evaluatePosition(const Board& board, Cell player) const {
        float score = 0.0f;
        
        for (int y = 0; y < BOARD_SIZE; y++) {
            for (int x = 0; x < BOARD_SIZE; x++) {
                if (board.at(x, y) == player) {
                    float pdx = x - BOARD_SIZE / 2.0f;
                    float pdy = y - BOARD_SIZE / 2.0f;
                    float dist = std::sqrt(pdx * pdx + pdy * pdy);
                    score += (BOARD_SIZE / 2.0f - dist) * m_weights->centerBonus;
                }
            }
        }
        
        return score;
    }
    
    const BotWeights* m_weights;
};

} // namespace Gomoku
