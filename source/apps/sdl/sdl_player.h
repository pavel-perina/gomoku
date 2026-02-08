#pragma once

// Placeholder for future SDL-based player implementation.
// Will implement the same Connection protocol as NcursesPlayer and Bot,
// but render to an SDL3/ImGui window instead of ncurses.
//
// Key differences from NcursesPlayer:
// - Mouse click on board grid for moves (+ keyboard arrows)
// - "New Game" button resets state instead of quitting
// - Must be thread-safe: game server + bot run in background threads

#include "common/board.h"
#include "common/connection.h"
#include "common/protocol.h"

namespace Gomoku {

class SdlPlayer {
    // TODO: Implement
};

} // namespace Gomoku
