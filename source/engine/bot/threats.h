#pragma once

#include "../common/board.h"
#include <array>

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

// Per-cell threat levels for both players, computed in one pass
struct ThreatScan {
    std::array<ThreatLevel, BOARD_CELLS> my{};
    std::array<ThreatLevel, BOARD_CELLS> opp{};
};

class ThreatDetector {
public:
    // Scan all empty cells once, return threat levels for both players
    ThreatScan scanAllThreats(const Board& board, Cell player) const {
        ThreatScan scan;
        Cell opponent = (player == Cell::Black) ? Cell::White : Cell::Black;

        for (int i = 0; i < BOARD_CELLS; i++) {
            Position pos = Position::fromIndex(i);
            if (!board.isEmpty(pos)) continue;

            scan.my[i] = evaluatePosition(board, pos, player);
            scan.opp[i] = evaluatePosition(board, pos, opponent);
        }

        return scan;
    }

    // Returns the best threat level if player places at pos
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
        // Count player stones and gaps in both directions
        int countForward = 0;
        int countBackward = 0;
        int gapsForward = 0;
        int gapsBackward = 0;
        bool openForward = false;
        bool openBackward = false;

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
};

} // namespace Gomoku
