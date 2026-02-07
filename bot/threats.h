#pragma once

#include "../common/board.h"
#include <vector>
#include <optional>

namespace Gomoku {

enum class ThreatLevel {
    None = 0,
    Two = 1,          // Two in a row with space
    ClosedThree = 2,  // OXXX_ or _XXXO
    BrokenThree = 3,  // XX_X_ or _X_XX with potential
    OpenThree = 4,    // _XXX_ - very dangerous
    ClosedFour = 5,   // XXXX_ or _XXXX - must block
    SplitFour = 6,    // XXX_X, XX_XX, X_XXX - must block
    OpenFour = 7,     // _XXXX_ - unstoppable
    Five = 8          // XXXXX - game over
};

struct Threat {
    ThreatLevel level;
    Position pos;           // Position that creates/blocks the threat
    std::vector<Position> line;  // The stones forming the threat
};

class ThreatDetector {
public:
    // Find all winning moves for player (positions that complete 5 or create unstoppable threats)
    std::vector<Position> findWinningMoves(const Board& board, Cell player) const {
        std::vector<Position> wins;

        for (int y = 0; y < BOARD_SIZE; y++) {
            for (int x = 0; x < BOARD_SIZE; x++) {
                Position pos{x, y};
                if (!board.isEmpty(pos)) continue;

                if (isWinningMove(board, pos, player)) {
                    wins.push_back(pos);
                }
            }
        }
        return wins;
    }

    // Find all moves that create open four (unstoppable threat)
    std::vector<Position> findOpenFourMoves(const Board& board, Cell player) const {
        std::vector<Position> threats;

        for (int y = 0; y < BOARD_SIZE; y++) {
            for (int x = 0; x < BOARD_SIZE; x++) {
                Position pos{x, y};
                if (!board.isEmpty(pos)) continue;

                if (createsOpenFour(board, pos, player)) {
                    threats.push_back(pos);
                }
            }
        }
        return threats;
    }

    // Find all moves that create closed four or split four (wins next turn if not blocked)
    std::vector<Position> findClosedFourMoves(const Board& board, Cell player) const {
        std::vector<Position> threats;

        for (int y = 0; y < BOARD_SIZE; y++) {
            for (int x = 0; x < BOARD_SIZE; x++) {
                Position pos{x, y};
                if (!board.isEmpty(pos)) continue;

                if (createsClosedOrSplitFour(board, pos, player)) {
                    threats.push_back(pos);
                }
            }
        }
        return threats;
    }

    // Check if placing at pos creates a closed four (XXXX_) or split four (XXX_X, XX_XX, X_XXX)
    bool createsClosedOrSplitFour(const Board& board, Position pos, Cell player) const {
        constexpr int dx[] = {1, 0, 1, 1};
        constexpr int dy[] = {0, 1, 1, -1};

        for (int dir = 0; dir < 4; dir++) {
            int count = 1;  // Count the position itself
            int gaps = 0;

            // Count forward (look for stones and gaps)
            int forward = 0;
            int forwardGaps = 0;
            for (int i = 1; i < 5; i++) {
                Position p{pos.x + dx[dir] * i, pos.y + dy[dir] * i};
                Cell c = board.at(p);
                if (c == player) {
                    forward++;
                } else if (c == Cell::Empty && forwardGaps == 0 && forward > 0) {
                    forwardGaps = 1;  // One gap allowed
                } else {
                    break;
                }
            }

            // Count backward
            int backward = 0;
            int backwardGaps = 0;
            for (int i = 1; i < 5; i++) {
                Position p{pos.x - dx[dir] * i, pos.y - dy[dir] * i};
                Cell c = board.at(p);
                if (c == player) {
                    backward++;
                } else if (c == Cell::Empty && backwardGaps == 0 && backward > 0) {
                    backwardGaps = 1;  // One gap allowed
                } else {
                    break;
                }
            }

            count = 1 + forward + backward;
            gaps = forwardGaps + backwardGaps;

            // Closed four: exactly 4 stones, with or without gap, at least one end blocked
            // Split four: exactly 4 stones with one gap
            if (count == 4 && gaps <= 1) {
                return true;
            }
        }
        return false;
    }

    // Check if placing at pos creates an open four (_XXXX_)
    bool createsOpenFour(const Board& board, Position pos, Cell player) const {
        constexpr int dx[] = {1, 0, 1, 1};
        constexpr int dy[] = {0, 1, 1, -1};

        for (int dir = 0; dir < 4; dir++) {
            int count = 1;  // Count the position itself
            bool openFront = false;
            bool openBack = false;

            // Count forward
            int forward = 0;
            for (int i = 1; i < 5; i++) {
                Position p{pos.x + dx[dir] * i, pos.y + dy[dir] * i};
                Cell c = board.at(p);
                if (c == player) {
                    forward++;
                } else {
                    if (c == Cell::Empty && i == forward + 1) openFront = true;
                    break;
                }
            }

            // Count backward
            int backward = 0;
            for (int i = 1; i < 5; i++) {
                Position p{pos.x - dx[dir] * i, pos.y - dy[dir] * i};
                Cell c = board.at(p);
                if (c == player) {
                    backward++;
                } else {
                    if (c == Cell::Empty && i == backward + 1) openBack = true;
                    break;
                }
            }

            count = 1 + forward + backward;

            // Open four: exactly 4 stones with both ends open
            if (count == 4 && openFront && openBack) {
                return true;
            }
        }
        return false;
    }
    
    // Check if placing at pos wins the game
    bool isWinningMove(const Board& board, Position pos, Cell player) const {
        // Check all 4 directions
        constexpr int dx[] = {1, 0, 1, 1};
        constexpr int dy[] = {0, 1, 1, -1};
        
        for (int dir = 0; dir < 4; dir++) {
            int count = 1;  // Count the position itself
            
            // Count forward
            for (int i = 1; i < 5; i++) {
                Position p{pos.x + dx[dir] * i, pos.y + dy[dir] * i};
                if (board.at(p) == player) count++;
                else break;
            }
            
            // Count backward
            for (int i = 1; i < 5; i++) {
                Position p{pos.x - dx[dir] * i, pos.y - dy[dir] * i};
                if (board.at(p) == player) count++;
                else break;
            }
            
            if (count >= 5) return true;
        }
        return false;
    }
    
    // Find positions that block opponent's immediate win
    std::vector<Position> findMustBlockPositions(const Board& board, Cell player) const {
        Cell opponent = (player == Cell::Black) ? Cell::White : Cell::Black;
        return findWinningMoves(board, opponent);
    }
    
    // Analyze a line for threats (returns threat level and key positions)
    // Line is extracted from board in a specific direction
    ThreatLevel analyzeLineAt(const Board& board, Position pos, int dx, int dy, Cell player) const {
        // Extract 9 cells centered on pos (4 on each side + center)
        // This covers all possible 5-in-a-row patterns through pos
        Cell line[9];
        Position positions[9];
        
        for (int i = -4; i <= 4; i++) {
            Position p{pos.x + dx * i, pos.y + dy * i};
            positions[i + 4] = p;
            line[i + 4] = board.at(p);  // Returns Empty for out-of-bounds
        }
        
        Cell opponent = (player == Cell::Black) ? Cell::White : Cell::Black;
        ThreatLevel maxThreat = ThreatLevel::None;
        
        // Check all windows of 5 that include the center position (index 4)
        for (int start = 0; start <= 4; start++) {
            int end = start + 5;
            if (end > 9) break;
            
            // Check if center (index 4) is in this window
            if (4 < start || 4 >= end) continue;
            
            ThreatLevel threat = analyzeWindow(line + start, 5, player, opponent);
            if (threat > maxThreat) {
                maxThreat = threat;
            }
        }
        
        return maxThreat;
    }
    
    // Comprehensive threat analysis for a position
    // Returns the best threat level if player places here
    ThreatLevel evaluatePosition(const Board& board, Position pos, Cell player) const {
        if (!board.isEmpty(pos)) return ThreatLevel::None;
        
        constexpr int dx[] = {1, 0, 1, 1};
        constexpr int dy[] = {0, 1, 1, -1};
        
        ThreatLevel maxThreat = ThreatLevel::None;
        
        for (int dir = 0; dir < 4; dir++) {
            ThreatLevel threat = analyzeDirection(board, pos, dx[dir], dy[dir], player);
            if (threat > maxThreat) {
                maxThreat = threat;
            }
        }
        
        return maxThreat;
    }

private:
    // Analyze what happens if player places at pos, looking in direction (dx, dy)
    ThreatLevel analyzeDirection(const Board& board, Position pos, int dx, int dy, Cell player) const {
        Cell opponent = (player == Cell::Black) ? Cell::White : Cell::Black;
        
        // Count player stones and gaps in both directions
        int countForward = 0;
        int countBackward = 0;
        int gapsForward = 0;
        int gapsBackward = 0;
        bool openForward = false;
        bool openBackward = false;
        Position gapPosForward{-1, -1};
        Position gapPosBackward{-1, -1};
        
        // Scan forward
        bool foundGap = false;
        for (int i = 1; i <= 5; i++) {
            Position p{pos.x + dx * i, pos.y + dy * i};
            Cell c = board.at(p);
            
            if (c == player) {
                countForward++;
            } else if (c == Cell::Empty) {
                if (!foundGap && countForward > 0) {
                    // Check if there are player stones after this empty (split pattern)
                    int extraStones = 0;
                    for (int j = i + 1; j <= 5; j++) {
                        Position p2{pos.x + dx * j, pos.y + dy * j};
                        if (board.at(p2) == player) extraStones++;
                        else break;
                    }
                    if (extraStones > 0) {
                        // Genuine gap (split pattern like XX_X)
                        gapsForward++;
                        gapPosForward = p;
                        foundGap = true;
                        countForward += extraStones;
                    } else {
                        // Open end after stones
                        openForward = true;
                    }
                } else if (countForward == 0) {
                    // Empty before any stones - marks open end
                    openForward = true;
                }
                break;
            } else {
                // Opponent stone - blocked
                break;
            }
        }

        // If we got stones but didn't hit opponent, check if open
        if (countForward > 0 && !foundGap) {
            Position endPos{pos.x + dx * (countForward + 1), pos.y + dy * (countForward + 1)};
            if (board.at(endPos) == Cell::Empty) {
                openForward = true;
            }
        }
        
        // Scan backward
        foundGap = false;
        for (int i = 1; i <= 5; i++) {
            Position p{pos.x - dx * i, pos.y - dy * i};
            Cell c = board.at(p);
            
            if (c == player) {
                countBackward++;
            } else if (c == Cell::Empty) {
                if (!foundGap && countBackward > 0) {
                    int extraStones = 0;
                    for (int j = i + 1; j <= 5; j++) {
                        Position p2{pos.x - dx * j, pos.y - dy * j};
                        if (board.at(p2) == player) extraStones++;
                        else break;
                    }
                    if (extraStones > 0) {
                        gapsBackward++;
                        gapPosBackward = p;
                        foundGap = true;
                        countBackward += extraStones;
                    } else {
                        openBackward = true;
                    }
                } else if (countBackward == 0) {
                    openBackward = true;
                }
                break;
            } else {
                break;
            }
        }
        
        if (countBackward > 0 && !foundGap) {
            Position endPos{pos.x - dx * (countBackward + 1), pos.y - dy * (countBackward + 1)};
            if (board.at(endPos) == Cell::Empty) {
                openBackward = true;
            }
        }
        
        // Total count including the new stone at pos
        int total = 1 + countForward + countBackward;
        int totalGaps = gapsForward + gapsBackward;
        bool isOpen = openForward && openBackward;
        bool isSemiOpen = openForward || openBackward;
        
        // Determine threat level
        if (total >= 5 && totalGaps == 0) {
            return ThreatLevel::Five;
        }
        
        if (total >= 5 && totalGaps == 1) {
            // Split pattern like XXX_X becomes XXXXX when filled
            return ThreatLevel::SplitFour;
        }
        
        if (total == 4) {
            if (isOpen) return ThreatLevel::OpenFour;
            if (isSemiOpen) return ThreatLevel::ClosedFour;
        }
        
        if (total == 3) {
            if (isOpen && totalGaps == 0) return ThreatLevel::OpenThree;
            if (totalGaps >= 1) return ThreatLevel::BrokenThree;
            if (isSemiOpen) return ThreatLevel::ClosedThree;
        }
        
        if (total == 2 && isSemiOpen) {
            return ThreatLevel::Two;
        }
        
        return ThreatLevel::None;
    }
    
    ThreatLevel analyzeWindow(const Cell* cells, int len, Cell player, Cell opponent) const {
        if (len < 5) return ThreatLevel::None;
        
        int playerCount = 0;
        int emptyCount = 0;
        int opponentCount = 0;
        
        for (int i = 0; i < 5; i++) {
            if (cells[i] == player) playerCount++;
            else if (cells[i] == Cell::Empty) emptyCount++;
            else opponentCount++;
        }
        
        // If opponent has stones in window, no threat possible
        if (opponentCount > 0) return ThreatLevel::None;
        
        if (playerCount == 5) return ThreatLevel::Five;
        if (playerCount == 4 && emptyCount == 1) return ThreatLevel::ClosedFour;
        if (playerCount == 3 && emptyCount == 2) return ThreatLevel::ClosedThree;
        if (playerCount == 2 && emptyCount == 3) return ThreatLevel::Two;
        
        return ThreatLevel::None;
    }
};

} // namespace Gomoku
