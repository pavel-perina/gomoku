#pragma once

#include <memory>
#include <iostream>
#include <vector>
#include <algorithm>
#include <limits>
#include <thread>
#include <cmath>
#include <random>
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
        
        Cell opponent = (m_myColor == Cell::Black) ? Cell::White : Cell::Black;
        
        // First move: play center or near center with some variation
        if (m_board.moveCount() == 0) {
            int center = BOARD_SIZE / 2;
            std::uniform_int_distribution<int> offset(-1, 1);
            return {center + offset(m_rng), center + offset(m_rng)};
        }
        
        // === HARDCODED ABSOLUTE PRIORITIES (Must-do moves) ===

        // Priority 1: Make five (immediate win)
        auto myWins = m_threats.findWinningMoves(m_board, m_myColor);
        if (!myWins.empty()) {
            std::cout << "[" << m_name << "] Immediate win!\n";
            std::uniform_int_distribution<size_t> dist(0, myWins.size() - 1);
            return myWins[dist(m_rng)];
        }

        // Priority 2: Block opponent's five (must block or lose)
        auto oppWins = m_threats.findWinningMoves(m_board, opponent);
        if (!oppWins.empty()) {
            std::cout << "[" << m_name << "] Blocking opponent's immediate win";
            if (oppWins.size() > 1) {
                std::cout << " (" << oppWins.size() << " threats!)";
            }
            std::cout << "\n";
            std::uniform_int_distribution<size_t> dist(0, oppWins.size() - 1);
            return oppWins[dist(m_rng)];
        }

        // Priority 3: Create own open four (unstoppable — opponent can't block both ends)
        auto myOpenFours = m_threats.findOpenFourMoves(m_board, m_myColor);
        if (!myOpenFours.empty()) {
            std::cout << "[" << m_name << "] Creating open four!\n";
            std::uniform_int_distribution<size_t> dist(0, myOpenFours.size() - 1);
            return myOpenFours[dist(m_rng)];
        }

        // Priority 4: Block opponent's open four creation (unstoppable if created)
        auto oppOpenFours = m_threats.findOpenFourMoves(m_board, opponent);
        if (!oppOpenFours.empty()) {
            std::cout << "[" << m_name << "] Blocking opponent's open four creation";
            if (oppOpenFours.size() > 1) {
                std::cout << " (" << oppOpenFours.size() << " threats!)";
            }
            std::cout << "\n";
            std::uniform_int_distribution<size_t> dist(0, oppOpenFours.size() - 1);
            return oppOpenFours[dist(m_rng)];
        }

        // Priority 5: Block opponent's closed/split four (they win next turn if not blocked)
        auto oppClosedFours = m_threats.findClosedFourMoves(m_board, opponent);
        if (!oppClosedFours.empty()) {
            std::cout << "[" << m_name << "] Blocking opponent's four";
            if (oppClosedFours.size() > 1) {
                std::cout << " (" << oppClosedFours.size() << " threats!)";
            }
            std::cout << "\n";
            std::uniform_int_distribution<size_t> dist(0, oppClosedFours.size() - 1);
            return oppClosedFours[dist(m_rng)];
        }

        // === WEIGHT-DRIVEN EVALUATION (Everything else) ===
        // Creating open four, forks, blocking threats, etc. emerge from weights + minimax
        
        // Generate candidate moves
        auto candidates = generateCandidates();
        
        if (candidates.empty()) {
            // Fallback: any empty cell
            for (int y = 0; y < BOARD_SIZE; y++) {
                for (int x = 0; x < BOARD_SIZE; x++) {
                    if (m_board.isEmpty({x, y})) {
                        return {x, y};
                    }
                }
            }
        }
        
        // Score candidates with improved threat-aware evaluation
        std::vector<std::pair<float, Position>> scored;
        std::uniform_real_distribution<float> noise(-0.01f, 0.01f);
        for (Position p : candidates) {
            float score = evaluateMoveWithThreats(p);
            // Add tiny random noise to break ties
            score += noise(m_rng);
            scored.push_back({score, p});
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
    
    // Evaluate a move considering both offensive and defensive threats
    float evaluateMoveWithThreats(Position pos) const {
        float score = 0.0f;
        Cell opponent = (m_myColor == Cell::Black) ? Cell::White : Cell::Black;
        
        // Check what threats we create
        ThreatLevel myThreat = m_threats.evaluatePosition(m_board, pos, m_myColor);
        ThreatLevel oppThreat = m_threats.evaluatePosition(m_board, pos, opponent);
        
        // Score based on threats we create
        score += threatToScore(myThreat);
        
        // Score based on threats we block (slightly less than creating our own)
        score += threatToScore(oppThreat) * m_weights.defenseFactor * 0.9f;
        
        // Add positional evaluation
        score += m_evaluator.evaluateMove(m_board, pos, m_myColor) * 0.1f;
        
        return score;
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
        Cell opponent = (currentPlayer == Cell::Black) ? Cell::White : Cell::Black;
        
        // Check for immediate wins for current player
        auto wins = m_threats.findWinningMoves(board, currentPlayer);
        if (!wins.empty()) {
            // Current player can win - this is great if maximizing (our turn),
            // terrible if minimizing (opponent's turn)
            bool isOurTurn = (currentPlayer == m_myColor);
            return isOurTurn ? m_weights.five : -m_weights.five;
        }
        
        // Check if opponent has winning threats that must be blocked
        auto oppWins = m_threats.findWinningMoves(board, opponent);
        if (!oppWins.empty()) {
            // Must block - only consider blocking moves
            std::vector<Position> candidates;
            for (const auto& blockPos : oppWins) {
                candidates.push_back(blockPos);
            }
            
            // If multiple winning moves for opponent, we're losing
            if (candidates.size() > 1) {
                bool isOurTurn = (currentPlayer == m_myColor);
                return isOurTurn ? -m_weights.five * 0.9f : m_weights.five * 0.9f;
            }
            
            // Single forced move
            board.applyMove(candidates[0]);
            float value = minimax(board, depth - 1, alpha, beta, !maximizing);
            undoMove(board);
            return value;
        }
        
        auto candidates = generateCandidatesFor(board);
        if (candidates.empty()) {
            return m_evaluator.evaluate(board, m_myColor);
        }
        
        // Move ordering: prioritize moves that create threats
        std::vector<std::pair<float, Position>> scored;
        for (Position p : candidates) {
            float score = 0.0f;
            ThreatLevel threat = m_threats.evaluatePosition(board, p, currentPlayer);
            score += threatToScore(threat);
            score += m_evaluator.evaluateMove(board, p, currentPlayer) * 0.1f;
            scored.push_back({score, p});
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
    
    std::vector<Position> generateCandidates() {
        return generateCandidatesFor(m_board);
    }
    
    std::vector<Position> generateCandidatesFor(const Board& board) {
        std::vector<Position> result;
        constexpr int RANGE = 2;  // Consider cells within 2 of existing stones
        
        std::array<bool, BOARD_CELLS> considered{};
        
        for (const Position& move : board.history()) {
            for (int dy = -RANGE; dy <= RANGE; dy++) {
                for (int dx = -RANGE; dx <= RANGE; dx++) {
                    Position p{move.x + dx, move.y + dy};
                    if (p.isValid() && board.isEmpty(p) && !considered[p.toIndex()]) {
                        considered[p.toIndex()] = true;
                        result.push_back(p);
                    }
                }
            }
        }
        
        // If no moves (empty board), start from center
        if (result.empty()) {
            result.push_back({BOARD_SIZE / 2, BOARD_SIZE / 2});
        }
        
        return result;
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
