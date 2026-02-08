#pragma once

#include <memory>
#include <iostream>
#include <vector>
#include <algorithm>
#include <limits>
#include <thread>
#include <cmath>
#include <random>
#include <optional>
#include "../common/board.h"
#include "../common/connection.h"
#include "../common/protocol.h"
#include "weights.h"
#include "evaluator.h"
#include "threats.h"

namespace Gomoku {

class Bot {
public:
    explicit Bot(std::unique_ptr<Connection> connection, const std::string& name = "Bot")
        : m_connection(std::move(connection))
        , m_name(name)
        , m_evaluator(m_weights)
        , m_rng(std::random_device{}())
    {}
    
    void setWeights(const BotWeights& weights) {
        m_weights = weights;
        m_evaluator.setWeights(m_weights);
    }
    
    bool loadWeights(const std::string& path) {
        if (m_weights.loadFromCsv(path)) {
            m_evaluator.setWeights(m_weights);
            return true;
        }
        return false;
    }
    
    const BotWeights& weights() const { return m_weights; }
    const std::string& name() const { return m_name; }
    
    void run() {
        std::cout << "[" << m_name << "] Starting\n";
        
        // Wait for welcome
        std::string msg = m_connection->recv();
        std::cout << "[" << m_name << "] <- " << msg << "\n";
        
        auto maybeColor = Protocol::parseWelcome(msg);
        if (!maybeColor) {
            std::cout << "[" << m_name << "] Invalid welcome message\n";
            return;
        }
        
        m_myColor = *maybeColor;
        std::cout << "[" << m_name << "] Playing as " << (m_myColor == Cell::Black ? "BLACK" : "WHITE") << "\n";
        
        m_board.reset();
        
        while (m_connection->isOpen()) {
            msg = m_connection->recv();
            if (msg.empty()) break;
            
            std::cout << "[" << m_name << "] <- " << msg << "\n";
            
            auto parsed = Protocol::parse(msg);
            
            if (parsed.type == Protocol::MSG_YOUR_TURN) {
                Position move = think();
                std::cout << "[" << m_name << "] Playing " << move.x << " " << move.y << "\n";
                
                m_connection->send(Protocol::move(move));
                m_board.applyMove(move);
            }
            else if (parsed.type == Protocol::MSG_OPPONENT) {
                auto maybePos = Protocol::parseOpponent(msg);
                if (maybePos) {
                    std::cout << "[" << m_name << "] Opponent played " << maybePos->x << " " << maybePos->y << "\n";
                    m_board.applyMove(*maybePos);
                }
            }
            else if (parsed.type == Protocol::MSG_GAME_OVER) {
                std::cout << "[" << m_name << "] Game over: " << parsed.arg1 << "\n";
                break;
            }
            else if (parsed.type == Protocol::MSG_ERROR) {
                std::cout << "[" << m_name << "] Error: " << parsed.arg1 << "\n";
            }
            else if (parsed.type == Protocol::MSG_RESET) {
                std::cout << "[" << m_name << "] Game reset\n";
                m_board.reset();
            }
        }
        
        std::cout << "[" << m_name << "] Finished\n";
    }

private:
    Position think() {
        std::cout << "[" << m_name << "] Thinking (depth " << m_weights.maxDepth << ")...\n";
        
        // First move: play center or near center with some variation
        if (m_board.moveCount() == 0) {
            int center = BOARD_SIZE / 2;
            std::uniform_int_distribution<int> offset(-1, 1);
            return {center + offset(m_rng), center + offset(m_rng)};
        }
        
        // === ONE SCAN for all threat detection ===
        auto scan = m_threats.scanAllThreats(m_board, m_myColor);

        // === HARDCODED ABSOLUTE PRIORITIES (Must-do moves) ===
        // Each priority just filters the pre-computed scan arrays

        auto pickRandom = [this](const std::vector<Position>& moves) -> Position {
            std::uniform_int_distribution<size_t> dist(0, moves.size() - 1);
            return moves[dist(m_rng)];
        };

        auto collectByLevel = [](const std::array<ThreatLevel, BOARD_CELLS>& threats,
                                  ThreatLevel level) {
            std::vector<Position> result;
            for (int i = 0; i < BOARD_CELLS; i++) {
                if (threats[i] == level) result.push_back(Position::fromIndex(i));
            }
            return result;
        };

        auto collectAboveLevel = [](const std::array<ThreatLevel, BOARD_CELLS>& threats,
                                     ThreatLevel minLevel, ThreatLevel maxLevel) {
            std::vector<Position> result;
            for (int i = 0; i < BOARD_CELLS; i++) {
                if (threats[i] >= minLevel && threats[i] <= maxLevel)
                    result.push_back(Position::fromIndex(i));
            }
            return result;
        };

        // Priority 1: Make five (immediate win)
        auto myWins = collectByLevel(scan.my, ThreatLevel::Five);
        if (!myWins.empty()) {
            std::cout << "[" << m_name << "] Immediate win!\n";
            return pickRandom(myWins);
        }

        // Priority 2: Block opponent's five (must block or lose)
        auto oppWins = collectByLevel(scan.opp, ThreatLevel::Five);
        if (!oppWins.empty()) {
            std::cout << "[" << m_name << "] Blocking opponent's immediate win";
            if (oppWins.size() > 1) std::cout << " (" << oppWins.size() << " threats!)";
            std::cout << "\n";
            return pickRandom(oppWins);
        }

        // Priority 3: Create own open four (unstoppable — opponent can't block both ends)
        auto myOpenFours = collectByLevel(scan.my, ThreatLevel::OpenFour);
        if (!myOpenFours.empty()) {
            std::cout << "[" << m_name << "] Creating open four!\n";
            return pickRandom(myOpenFours);
        }

        // Priority 4: Block opponent's open four creation (unstoppable if created)
        auto oppOpenFours = collectByLevel(scan.opp, ThreatLevel::OpenFour);
        if (!oppOpenFours.empty()) {
            std::cout << "[" << m_name << "] Blocking opponent's open four creation";
            if (oppOpenFours.size() > 1) std::cout << " (" << oppOpenFours.size() << " threats!)";
            std::cout << "\n";
            return pickRandom(oppOpenFours);
        }

        // Priority 5: Block opponent's closed/split four (they win next turn if not blocked)
        auto oppFours = collectAboveLevel(scan.opp, ThreatLevel::ClosedFour, ThreatLevel::SplitFour);
        if (!oppFours.empty()) {
            std::cout << "[" << m_name << "] Blocking opponent's four";
            if (oppFours.size() > 1) std::cout << " (" << oppFours.size() << " threats!)";
            std::cout << "\n";
            return pickRandom(oppFours);
        }

        // Priority 6: Forced four sequence (unlimited depth)
        auto forcedWin = tryForcedFourSequence(m_board, m_myColor);
        if (forcedWin) {
            std::cout << "[" << m_name << "] Forced win through fours!\n";
            return *forcedWin;
        }

        // === WEIGHT-DRIVEN EVALUATION (Everything else) ===
        // Reuse scan results instead of re-calling evaluatePosition

        // Generate candidate moves
        auto candidates = generateCandidates();

        // Score candidates using cached threat scan
        std::vector<std::pair<float, Position>> scored;
        std::uniform_real_distribution<float> noise(-0.01f, 0.01f);
        for (int i = 0; i < BOARD_CELLS; i++) {
            if (!candidates[i]) continue;
            Position p = Position::fromIndex(i);
            float score = scoreMoveFromScan(scan, i, p);
            score += noise(m_rng);
            scored.push_back({score, p});
        }

        if (scored.empty()) {
            // Fallback: any empty cell
            for (int y = 0; y < BOARD_SIZE; y++) {
                for (int x = 0; x < BOARD_SIZE; x++) {
                    if (m_board.isEmpty({x, y})) {
                        return {x, y};
                    }
                }
            }
        }

        std::sort(scored.begin(), scored.end(), [](auto& a, auto& b) {
            return a.first > b.first;
        });

        // Keep top N for deeper search
        if ((int)scored.size() > m_weights.beamWidth) {
            scored.resize(m_weights.beamWidth);
        }
        
        // Minimax search
        std::vector<Position> bestMoves;
        float bestScore = -std::numeric_limits<float>::infinity();
        constexpr float SCORE_EPSILON = 0.1f;  // Moves within this range are considered equal

        for (auto& [_, pos] : scored) {
            // Make move
            Board testBoard = m_board;
            testBoard.applyMove(pos);

            // Check for immediate win
            if (testBoard.checkResult() != GameResult::Ongoing) {
                return pos;
            }

            float score = -minimax(testBoard, m_weights.maxDepth - 1,
                                   -std::numeric_limits<float>::infinity(),
                                   std::numeric_limits<float>::infinity(),
                                   false);

            // Keep track of all moves with similar scores
            if (score > bestScore + SCORE_EPSILON) {
                bestScore = score;
                bestMoves.clear();
                bestMoves.push_back(pos);
            } else if (score >= bestScore - SCORE_EPSILON) {
                bestMoves.push_back(pos);
            }
        }

        // Randomly select among best moves
        Position bestMove = bestMoves[0];
        if (bestMoves.size() > 1) {
            std::uniform_int_distribution<size_t> dist(0, bestMoves.size() - 1);
            bestMove = bestMoves[dist(m_rng)];
        }

        std::cout << "[" << m_name << "] Best move: " << bestMove.x << " " << bestMove.y
                  << " (score: " << bestScore << ", " << bestMoves.size() << " similar)\n";
        return bestMove;
    }
    
    // Score a move using pre-computed threat scan (no re-scanning)
    float scoreMoveFromScan(const ThreatScan& scan, int cellIndex, Position pos) const {
        float score = 0.0f;

        score += threatToScore(scan.my[cellIndex]);
        score += threatToScore(scan.opp[cellIndex]) * m_weights.defenseFactor * 0.9f;
        score += m_evaluator.evaluateMove(m_board, pos, m_myColor) * 0.1f;

        return score;
    }
    
    // Search for forced win through chains of fours (unlimited depth)
    // A closed/split four forces exactly one response. Follow these chains
    // until the attacker wins or runs out of fours.
    std::optional<Position> tryForcedFourSequence(const Board& board, Cell player, int depth = 0) {
        if (depth > 50) return std::nullopt;
        Cell opponent = (player == Cell::Black) ? Cell::White : Cell::Black;

        for (int i = 0; i < BOARD_CELLS; i++) {
            Position pos = Position::fromIndex(i);
            if (!board.isEmpty(pos)) continue;
            ThreatLevel level = m_threats.evaluatePosition(board, pos, player);
            if (level != ThreatLevel::ClosedFour && level != ThreatLevel::SplitFour) continue;

            Board testBoard = board;
            testBoard.applyMove(pos);

            if (testBoard.checkResult() != GameResult::Ongoing) return pos;

            // Find cells that complete five (defender must block these)
            std::vector<Position> completions;
            for (int j = 0; j < BOARD_CELLS; j++) {
                Position p = Position::fromIndex(j);
                if (!testBoard.isEmpty(p)) continue;
                if (m_threats.evaluatePosition(testBoard, p, player) >= ThreatLevel::Five)
                    completions.push_back(p);
            }

            if (completions.size() > 1) return pos;  // Unblockable — two ways to win
            if (completions.size() != 1) continue;

            testBoard.applyMove(completions[0]);  // Defender forced block

            if (testBoard.checkResult() != GameResult::Ongoing) continue;

            // Check defender's block didn't create a counter-five
            bool counterThreat = false;
            for (int j = 0; j < BOARD_CELLS; j++) {
                Position p = Position::fromIndex(j);
                if (!testBoard.isEmpty(p)) continue;
                if (m_threats.evaluatePosition(testBoard, p, opponent) >= ThreatLevel::Five) {
                    counterThreat = true;
                    break;
                }
            }
            if (counterThreat) continue;

            // Recurse: can attacker create another four?
            if (tryForcedFourSequence(testBoard, player, depth + 1)) return pos;
        }
        return std::nullopt;
    }

    float threatToScore(ThreatLevel level) const {
        switch (level) {
            case ThreatLevel::Five:       return m_weights.five;
            case ThreatLevel::OpenFour:   return m_weights.openFour;
            case ThreatLevel::SplitFour:  return m_weights.closedFour * 1.5f;
            case ThreatLevel::ClosedFour: return m_weights.closedFour;
            case ThreatLevel::BrokenThree: return m_weights.openThree * 0.8f;
            case ThreatLevel::OpenThree:  return m_weights.openThree;
            case ThreatLevel::ClosedThree: return m_weights.closedThree;
            case ThreatLevel::Two:        return m_weights.openTwo;
            default:                      return 0.0f;
        }
    }
    
    float minimax(Board& board, int depth, float alpha, float beta, bool maximizing) {
        GameResult result = board.checkResult();
        
        // Terminal state
        if (result != GameResult::Ongoing) {
            if ((result == GameResult::BlackWins && m_myColor == Cell::Black) ||
                (result == GameResult::WhiteWins && m_myColor == Cell::White)) {
                return m_weights.five;  // We win
            }
            if (result == GameResult::Draw) {
                return 0.0f;
            }
            return -m_weights.five;  // We lose
        }
        
        // Depth limit
        if (depth <= 0) {
            return m_evaluator.evaluate(board, m_myColor);
        }
        
        Cell currentPlayer = board.currentPlayer();

        // One scan for this node: wins, threats, and move ordering
        auto nodeScan = m_threats.scanAllThreats(board, currentPlayer);
        // nodeScan.my = currentPlayer's threats, nodeScan.opp = opponent's threats

        // Check for immediate wins for current player
        bool hasWin = false;
        for (int i = 0; i < BOARD_CELLS; i++) {
            if (nodeScan.my[i] >= ThreatLevel::Five) { hasWin = true; break; }
        }
        if (hasWin) {
            bool isOurTurn = (currentPlayer == m_myColor);
            return isOurTurn ? m_weights.five : -m_weights.five;
        }

        // Check if opponent has winning threats that must be blocked
        std::vector<Position> mustBlock;
        for (int i = 0; i < BOARD_CELLS; i++) {
            if (nodeScan.opp[i] >= ThreatLevel::Five)
                mustBlock.push_back(Position::fromIndex(i));
        }
        if (!mustBlock.empty()) {
            if (mustBlock.size() > 1) {
                bool isOurTurn = (currentPlayer == m_myColor);
                return isOurTurn ? -m_weights.five * 0.9f : m_weights.five * 0.9f;
            }
            board.applyMove(mustBlock[0]);
            float value = minimax(board, depth - 1, alpha, beta, !maximizing);
            undoMove(board);
            return value;
        }

        auto candidates = generateCandidatesFor(board);

        // Move ordering using cached scan (no re-evaluation)
        std::vector<std::pair<float, Position>> scored;
        for (int i = 0; i < BOARD_CELLS; i++) {
            if (!candidates[i]) continue;
            Position p = Position::fromIndex(i);
            float score = threatToScore(nodeScan.my[i]);
            score += m_evaluator.evaluateMove(board, p, currentPlayer) * 0.1f;
            scored.push_back({score, p});
        }
        if (scored.empty()) {
            return m_evaluator.evaluate(board, m_myColor);
        }
        std::sort(scored.begin(), scored.end(), [](auto& a, auto& b) {
            return a.first > b.first;
        });
        
        // Limit breadth
        if ((int)scored.size() > m_weights.beamWidth) {
            scored.resize(m_weights.beamWidth);
        }
        
        if (maximizing) {
            float value = -std::numeric_limits<float>::infinity();
            for (auto& [_, pos] : scored) {
                board.applyMove(pos);
                value = std::max(value, minimax(board, depth - 1, alpha, beta, false));
                undoMove(board);
                
                alpha = std::max(alpha, value);
                if (beta <= alpha) break;
            }
            return value;
        } else {
            float value = std::numeric_limits<float>::infinity();
            for (auto& [_, pos] : scored) {
                board.applyMove(pos);
                value = std::min(value, minimax(board, depth - 1, alpha, beta, true));
                undoMove(board);
                
                beta = std::min(beta, value);
                if (beta <= alpha) break;
            }
            return value;
        }
    }
    
    std::array<bool, BOARD_CELLS> generateCandidates() {
        return generateCandidatesFor(m_board);
    }

    std::array<bool, BOARD_CELLS> generateCandidatesFor(const Board& board) {
        std::array<bool, BOARD_CELLS> mask{};
        constexpr int RANGE = 2;  // Consider cells within 2 of existing stones

        for (const Position& move : board.history()) {
            for (int dy = -RANGE; dy <= RANGE; dy++) {
                for (int dx = -RANGE; dx <= RANGE; dx++) {
                    Position p{move.x + dx, move.y + dy};
                    if (p.isValid() && board.isEmpty(p)) {
                        mask[p.toIndex()] = true;
                    }
                }
            }
        }

        // If no moves (empty board), use center
        if (board.history().empty()) {
            mask[Position{BOARD_SIZE / 2, BOARD_SIZE / 2}.toIndex()] = true;
        }

        return mask;
    }
    
    void undoMove(Board& board) {
        // Hacky but works: recreate board from history minus last move
        auto history = board.history();
        if (history.empty()) return;
        history.pop_back();
        
        board.reset();
        for (Position p : history) {
            board.applyMove(p);
        }
    }
    
    std::unique_ptr<Connection> m_connection;
    std::string m_name;
    BotWeights m_weights;
    Evaluator m_evaluator;
    ThreatDetector m_threats;
    Board m_board;
    Cell m_myColor = Cell::Black;
    std::mt19937 m_rng;
};

} // namespace Gomoku
