#pragma once

#include <memory>
#include <string>
#include <thread>
#include <mutex>
#include <queue>
#include <atomic>
#include <ncurses.h>
#include "../common/board.h"
#include "../common/connection.h"
#include "../common/protocol.h"

namespace Gomoku {

class NcursesPlayer {
public:
    explicit NcursesPlayer(std::unique_ptr<Connection> connection)
        : m_connection(std::move(connection))
    {}

    ~NcursesPlayer() {
        m_running = false;
        if (m_recvThread.joinable()) {
            m_connection->close();
            m_recvThread.join();
        }
        endwin();
    }

    void run() {
        initNcurses();

        // Wait for WELCOME
        std::string msg = m_connection->recv();
        auto maybeColor = Protocol::parseWelcome(msg);
        if (!maybeColor) {
            endwin();
            std::cerr << "Invalid welcome message\n";
            return;
        }
        m_myColor = *maybeColor;
        m_board.reset();

        // Start receive thread
        m_running = true;
        m_recvThread = std::thread([this]() { recvLoop(); });

        // Main loop: render + handle input
        while (m_running) {
            processMessages();
            drawBoard();
            handleInput();
        }
    }

private:
    enum class Color : int { BlackPiece = 1, WhitePiece = 2, LastMove = 3, Cursor = 4 };

    void initNcurses() {
        initscr();
        cbreak();
        noecho();
        keypad(stdscr, TRUE);
        timeout(100);
        curs_set(0);

        if (has_colors()) {
            start_color();
            use_default_colors();
            init_pair((int)Color::BlackPiece, COLOR_GREEN, -1);
            init_pair((int)Color::WhitePiece, COLOR_RED, -1);
            init_pair((int)Color::LastMove, COLOR_YELLOW, -1);
            init_pair((int)Color::Cursor, COLOR_WHITE, COLOR_GREEN);
        }
    }

    void drawBoard() {
        erase();

        // Header
        const char* colorStr = (m_myColor == Cell::Black) ? "BLACK (X)" : "WHITE (O)";
        mvprintw(0, 0, "Gomoku - You: %s   Move: %d", colorStr, m_board.moveCount());

        // Column headers
        move(2, 3);
        for (int x = 0; x < BOARD_SIZE; x++) {
            printw("%2d ", x);
        }

        // Board rows
        for (int y = 0; y < BOARD_SIZE; y++) {
            mvprintw(3 + y, 0, "%2d ", y);
            for (int x = 0; x < BOARD_SIZE; x++) {
                Cell cell = m_board.at(x, y);
                bool isCursor = (x == m_cursorX && y == m_cursorY);
                bool isLastMove = isLastMoveAt(x, y);

                char ch = '.';
                int colorPair = 0;

                if (cell == Cell::Black) {
                    ch = 'X';
                    colorPair = (int)Color::BlackPiece;
                } else if (cell == Cell::White) {
                    ch = 'O';
                    colorPair = (int)Color::WhitePiece;
                }

                if (isLastMove && cell != Cell::Empty) {
                    colorPair = (int)Color::LastMove;
                }

                if (isCursor) {
                    attron(A_REVERSE);
                }
                if (colorPair && has_colors()) {
                    attron(COLOR_PAIR(colorPair));
                }
                if (isLastMove && cell != Cell::Empty) {
                    attron(A_BOLD);
                }

                printw(" %c ", ch);

                if (isLastMove && cell != Cell::Empty) {
                    attroff(A_BOLD);
                }
                if (colorPair && has_colors()) {
                    attroff(COLOR_PAIR(colorPair));
                }
                if (isCursor) {
                    attroff(A_REVERSE);
                }
            }
        }

        // Instructions and status
        int statusRow = 3 + BOARD_SIZE + 1;
        mvprintw(statusRow, 0, "Arrows: move | Enter: place | Q: quit");
        mvprintw(statusRow + 1, 0, "Status: %s", m_status.c_str());

        refresh();
    }

    void handleInput() {
        int ch = getch();
        if (ch == ERR) return;

        switch (ch) {
            case KEY_UP:
                if (m_cursorY > 0) m_cursorY--;
                break;
            case KEY_DOWN:
                if (m_cursorY < BOARD_SIZE - 1) m_cursorY++;
                break;
            case KEY_LEFT:
                if (m_cursorX > 0) m_cursorX--;
                break;
            case KEY_RIGHT:
                if (m_cursorX < BOARD_SIZE - 1) m_cursorX++;
                break;
            case '\n':
            case KEY_ENTER:
                if (m_myTurn && m_board.isEmpty({m_cursorX, m_cursorY})) {
                    Position pos{m_cursorX, m_cursorY};
                    m_connection->send(Protocol::move(pos));
                    m_board.applyMove(pos);
                    m_myTurn = false;
                    m_status = "Waiting for opponent...";
                } else if (m_myTurn) {
                    m_status = "Cell occupied! Choose another.";
                }
                break;
            case 'q':
            case 'Q':
                m_connection->send(Protocol::quit());
                m_running = false;
                break;
        }
    }

    void recvLoop() {
        while (m_running && m_connection->isOpen()) {
            std::string msg = m_connection->recv();
            if (msg.empty()) break;

            std::lock_guard<std::mutex> lock(m_msgMutex);
            m_msgQueue.push(msg);
        }
    }

    void processMessages() {
        std::lock_guard<std::mutex> lock(m_msgMutex);
        while (!m_msgQueue.empty()) {
            std::string msg = m_msgQueue.front();
            m_msgQueue.pop();

            auto parsed = Protocol::parse(msg);

            if (parsed.type == Protocol::MSG_YOUR_TURN) {
                m_myTurn = true;
                m_status = "Your turn";
            } else if (parsed.type == Protocol::MSG_OPPONENT) {
                auto maybePos = Protocol::parseOpponent(msg);
                if (maybePos) {
                    m_board.applyMove(*maybePos);
                }
            } else if (parsed.type == Protocol::MSG_GAME_OVER) {
                if (parsed.arg1 == Protocol::RESULT_WIN) {
                    m_status = "You win!  Press Q to exit.";
                } else if (parsed.arg1 == Protocol::RESULT_LOSS) {
                    m_status = "You lose.  Press Q to exit.";
                } else if (parsed.arg1 == Protocol::RESULT_DRAW) {
                    m_status = "Draw.  Press Q to exit.";
                } else {
                    m_status = "Opponent quit.  Press Q to exit.";
                }
                m_myTurn = false;
                m_gameOver = true;
            } else if (parsed.type == Protocol::MSG_ERROR) {
                m_status = "Error: " + parsed.arg1;
            }
        }
    }

    bool isLastMoveAt(int x, int y) const {
        const auto& history = m_board.history();
        if (history.empty()) return false;
        const auto& last = history.back();
        return last.x == x && last.y == y;
    }

    std::unique_ptr<Connection> m_connection;
    Board m_board;
    Cell m_myColor = Cell::Black;
    int m_cursorX = BOARD_SIZE / 2;
    int m_cursorY = BOARD_SIZE / 2;
    bool m_myTurn = false;
    bool m_gameOver = false;
    std::atomic<bool> m_running{false};
    std::string m_status = "Waiting for game to start...";

    std::thread m_recvThread;
    std::mutex m_msgMutex;
    std::queue<std::string> m_msgQueue;
};

} // namespace Gomoku
