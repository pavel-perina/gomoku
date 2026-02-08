#pragma once

#include <memory>
#include <iostream>
#include <fstream>
#include <chrono>
#include "../common/board.h"
#include "../common/connection.h"
#include "../common/protocol.h"

namespace Gomoku {

class Server {
public:
    Server(std::unique_ptr<Connection> black, std::unique_ptr<Connection> white)
        : m_black(std::move(black))
        , m_white(std::move(white))
    {}
    
    void setReplayFile(const std::string& path) {
        m_replayPath = path;
    }
    
    GameResult run() {
        std::cout << "[Server] Game starting\n";
        
        // Send welcome messages
        m_black->send(Protocol::welcome(Cell::Black));
        m_white->send(Protocol::welcome(Cell::White));
        
        std::cout << "[Server] Sent WELCOME to both players\n";
        
        m_board.reset();
        
        while (true) {
            Connection* current = m_board.isBlackTurn() ? m_black.get() : m_white.get();
            Connection* opponent = m_board.isBlackTurn() ? m_white.get() : m_black.get();
            const char* currentName = m_board.isBlackTurn() ? "Black" : "White";
            
            // Tell current player it's their turn
            current->send(Protocol::yourTurn());
            std::cout << "[Server] YOUR_TURN -> " << currentName << "\n";
            
            // Wait for move
            std::string msg = current->recv();
            std::cout << "[Server] " << currentName << " <- " << msg << "\n";
            
            if (msg.empty() || !current->isOpen()) {
                std::cout << "[Server] " << currentName << " disconnected\n";
                opponent->send(Protocol::gameOver(Protocol::RESULT_OPPONENT_QUIT));
                return m_board.isBlackTurn() ? GameResult::WhiteWins : GameResult::BlackWins;
            }
            
            auto parsed = Protocol::parse(msg);
            
            if (parsed.type == Protocol::MSG_QUIT) {
                std::cout << "[Server] " << currentName << " quit\n";
                opponent->send(Protocol::gameOver(Protocol::RESULT_OPPONENT_QUIT));
                return m_board.isBlackTurn() ? GameResult::WhiteWins : GameResult::BlackWins;
            }
            
            auto maybePos = Protocol::parseMove(msg);
            if (!maybePos) {
                std::cout << "[Server] Invalid message format from " << currentName << "\n";
                current->send(Protocol::error("invalid message"));
                continue;
            }
            
            Position pos = *maybePos;
            
            if (!m_board.applyMove(pos)) {
                std::cout << "[Server] Invalid move from " << currentName << ": " << pos.x << " " << pos.y << "\n";
                current->send(Protocol::error("invalid move"));
                continue;
            }
            
            std::cout << "[Server] " << currentName << " played " << pos.x << " " << pos.y << "\n";
            
            // Notify opponent
            opponent->send(Protocol::opponent(pos));
            
            // Check game end
            GameResult result = m_board.checkResult();
            if (result != GameResult::Ongoing) {
                std::cout << "[Server] Game over: " << resultToString(result) << "\n";
                
                sendGameOver(result);
                saveReplay();
                return result;
            }
        }
    }
    
    const Board& board() const { return m_board; }

private:
    void sendGameOver(GameResult result) {
        const char* blackResult;
        const char* whiteResult;
        
        switch (result) {
            case GameResult::BlackWins:
                blackResult = Protocol::RESULT_WIN;
                whiteResult = Protocol::RESULT_LOSS;
                break;
            case GameResult::WhiteWins:
                blackResult = Protocol::RESULT_LOSS;
                whiteResult = Protocol::RESULT_WIN;
                break;
            case GameResult::Draw:
                blackResult = Protocol::RESULT_DRAW;
                whiteResult = Protocol::RESULT_DRAW;
                break;
            default:
                return;
        }
        
        m_black->send(Protocol::gameOver(blackResult));
        m_white->send(Protocol::gameOver(whiteResult));
    }
    
    void saveReplay() {
        if (m_replayPath.empty()) return;
        
        std::ofstream file(m_replayPath);
        if (!file) {
            std::cout << "[Server] Failed to save replay to " << m_replayPath << "\n";
            return;
        }
        
        auto now = std::chrono::system_clock::now();
        auto time = std::chrono::system_clock::to_time_t(now);
        
        file << "# Gomoku replay\n";
        file << "# Date: " << std::ctime(&time);
        file << "# Result: " << resultToString(m_board.checkResult()) << "\n";
        file << "\n";
        
        const auto& history = m_board.history();
        for (size_t i = 0; i < history.size(); i++) {
            char color = (i % 2 == 0) ? 'B' : 'W';
            file << i << " " << color << " " << history[i].x << " " << history[i].y << "\n";
        }
        
        std::cout << "[Server] Replay saved to " << m_replayPath << "\n";
    }
    
    static const char* resultToString(GameResult r) {
        switch (r) {
            case GameResult::BlackWins: return "BLACK_WINS";
            case GameResult::WhiteWins: return "WHITE_WINS";
            case GameResult::Draw: return "DRAW";
            default: return "ONGOING";
        }
    }
    
    std::unique_ptr<Connection> m_black;
    std::unique_ptr<Connection> m_white;
    Board m_board;
    std::string m_replayPath;
};

} // namespace Gomoku
