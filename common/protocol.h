#pragma once

#include <string>
#include <optional>
#include <sstream>
#include "board.h"

namespace Gomoku::Protocol {

// Server -> Client messages
constexpr const char* MSG_WELCOME = "WELCOME";      // WELCOME BLACK|WHITE
constexpr const char* MSG_YOUR_TURN = "YOUR_TURN";
constexpr const char* MSG_OPPONENT = "OPPONENT";    // OPPONENT x y
constexpr const char* MSG_GAME_OVER = "GAME_OVER";  // GAME_OVER WIN|LOSS|DRAW|OPPONENT_QUIT
constexpr const char* MSG_ERROR = "ERROR";          // ERROR reason
constexpr const char* MSG_RESET = "RESET";

// Client -> Server messages
constexpr const char* MSG_MOVE = "MOVE";            // MOVE x y
constexpr const char* MSG_QUIT = "QUIT";

// Results
constexpr const char* RESULT_WIN = "WIN";
constexpr const char* RESULT_LOSS = "LOSS";
constexpr const char* RESULT_DRAW = "DRAW";
constexpr const char* RESULT_OPPONENT_QUIT = "OPPONENT_QUIT";

// Colors
constexpr const char* COLOR_BLACK = "BLACK";
constexpr const char* COLOR_WHITE = "WHITE";

// Message builders
inline std::string welcome(Cell color) {
    return std::string(MSG_WELCOME) + " " + (color == Cell::Black ? COLOR_BLACK : COLOR_WHITE);
}

inline std::string yourTurn() {
    return MSG_YOUR_TURN;
}

inline std::string opponent(Position p) {
    return std::string(MSG_OPPONENT) + " " + p.toString();
}

inline std::string gameOver(const char* result) {
    return std::string(MSG_GAME_OVER) + " " + result;
}

inline std::string error(const std::string& reason) {
    return std::string(MSG_ERROR) + " " + reason;
}

inline std::string reset() {
    return MSG_RESET;
}

inline std::string move(Position p) {
    return std::string(MSG_MOVE) + " " + p.toString();
}

inline std::string quit() {
    return MSG_QUIT;
}

// Message parsing
struct ParsedMessage {
    std::string type;
    std::string arg1;
    std::string arg2;
};

inline ParsedMessage parse(const std::string& msg) {
    ParsedMessage result;
    std::istringstream iss(msg);
    iss >> result.type >> result.arg1 >> result.arg2;
    return result;
}

inline std::optional<Position> parseMove(const std::string& msg) {
    auto parsed = parse(msg);
    if (parsed.type != MSG_MOVE) return std::nullopt;
    
    try {
        int x = std::stoi(parsed.arg1);
        int y = std::stoi(parsed.arg2);
        Position p{x, y};
        if (p.isValid()) return p;
    } catch (...) {}
    
    return std::nullopt;
}

inline std::optional<Position> parseOpponent(const std::string& msg) {
    auto parsed = parse(msg);
    if (parsed.type != MSG_OPPONENT) return std::nullopt;
    
    try {
        int x = std::stoi(parsed.arg1);
        int y = std::stoi(parsed.arg2);
        Position p{x, y};
        if (p.isValid()) return p;
    } catch (...) {}
    
    return std::nullopt;
}

inline std::optional<Cell> parseWelcome(const std::string& msg) {
    auto parsed = parse(msg);
    if (parsed.type != MSG_WELCOME) return std::nullopt;
    
    if (parsed.arg1 == COLOR_BLACK) return Cell::Black;
    if (parsed.arg1 == COLOR_WHITE) return Cell::White;
    return std::nullopt;
}

} // namespace Gomoku::Protocol
