#pragma once

#include <memory>
#include <string>
#include <thread>
#include <mutex>
#include <queue>
#include <atomic>
#include <optional>

#include "common/board.h"
#include "common/connection.h"
#include "common/protocol.h"

namespace Gomoku {

// Game state exposed to the SDL render loop (read via lock)
struct SdlGameState {
    Board board;
    Cell myColor = Cell::Black;
    bool myTurn = false;
    bool gameOver = false;
    bool gameActive = false;
    std::string status = "Press New Game to start";
    std::optional<Position> lastBlackMove;
    std::optional<Position> lastWhiteMove;
    std::optional<WinLine> winLine;
};

class SdlPlayer {
public:
    explicit SdlPlayer(std::unique_ptr<Connection> connection)
        : m_connection(std::move(connection))
    {}

    ~SdlPlayer() {
        stop();
    }

    // Start the player: wait for WELCOME, then spawn receiver thread
    void start() {
        std::string msg = m_connection->recv();
        auto maybeColor = Protocol::parseWelcome(msg);
        if (!maybeColor) return;

        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_state.myColor = *maybeColor;
            m_state.board.reset();
            m_state.gameOver = false;
            m_state.gameActive = true;
            m_state.myTurn = false;
            m_state.status = "Game started. Waiting...";
            m_state.lastBlackMove = std::nullopt;
            m_state.lastWhiteMove = std::nullopt;
            m_state.winLine = std::nullopt;
        }

        m_running = true;
        m_recvThread = std::thread([this]() { recvLoop(); });
    }

    void stop() {
        m_running = false;
        if (m_connection && m_connection->isOpen()) {
            m_connection->close();
        }
        if (m_recvThread.joinable()) {
            m_recvThread.join();
        }
    }

    // Try to place a move (called from main thread)
    bool tryMove(Position pos) {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_state.myTurn || m_state.gameOver) return false;
        if (!m_state.board.isValidMove(pos)) return false;

        // Track last move
        if (m_state.myColor == Cell::Black) {
            m_state.lastBlackMove = pos;
        } else {
            m_state.lastWhiteMove = pos;
        }

        m_state.board.applyMove(pos);
        m_connection->send(Protocol::move(pos));
        m_state.myTurn = false;
        m_state.status = "Waiting for opponent...";
        return true;
    }

    // Send quit message
    void quit() {
        if (m_connection && m_connection->isOpen()) {
            m_connection->send(Protocol::quit());
        }
    }

    // Read game state (called from main/render thread)
    SdlGameState getState() const {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_state;
    }

    bool isRunning() const { return m_running; }

private:
    void recvLoop() {
        while (m_running && m_connection->isOpen()) {
            std::string msg = m_connection->recv();
            if (msg.empty()) break;

            auto parsed = Protocol::parse(msg);

            std::lock_guard<std::mutex> lock(m_mutex);

            if (parsed.type == Protocol::MSG_YOUR_TURN) {
                m_state.myTurn = true;
                m_state.status = "Your turn";
            } else if (parsed.type == Protocol::MSG_OPPONENT) {
                auto maybePos = Protocol::parseOpponent(msg);
                if (maybePos) {
                    // Track last move by opponent's color
                    if (m_state.myColor == Cell::Black) {
                        m_state.lastWhiteMove = *maybePos;
                    } else {
                        m_state.lastBlackMove = *maybePos;
                    }
                    m_state.board.applyMove(*maybePos);
                }
            } else if (parsed.type == Protocol::MSG_GAME_OVER) {
                m_state.gameOver = true;
                m_state.myTurn = false;
                m_state.winLine = m_state.board.findWinLine();

                if (parsed.arg1 == Protocol::RESULT_WIN) {
                    m_state.status = "You win!";
                } else if (parsed.arg1 == Protocol::RESULT_LOSS) {
                    m_state.status = "You lose.";
                } else if (parsed.arg1 == Protocol::RESULT_DRAW) {
                    m_state.status = "Draw.";
                } else {
                    m_state.status = "Opponent quit.";
                }
            } else if (parsed.type == Protocol::MSG_ERROR) {
                m_state.status = "Error: " + parsed.arg1;
            }
        }
    }

    std::unique_ptr<Connection> m_connection;
    mutable std::mutex m_mutex;
    std::atomic<bool> m_running{false};
    std::thread m_recvThread;
    SdlGameState m_state;
};

} // namespace Gomoku
