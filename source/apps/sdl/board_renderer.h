#pragma once

#include <SDL3/SDL.h>
#include "common/board.h"
#include <optional>

namespace Gomoku {

// ── Layout constants (easy to tweak) ─────────────────────────
namespace BoardStyle {
    constexpr int   CELL_SIZE       = 25;
    constexpr int   BOARD_PIXELS    = CELL_SIZE * (BOARD_SIZE - 1);
    constexpr int   MARGIN          = 30;           // space for coordinate labels
    constexpr int   TOTAL_SIZE      = BOARD_PIXELS + 2 * MARGIN;

    // Symbol sizing
    constexpr int   SYMBOL_HALF     = CELL_SIZE / 2 - 3;  // half-size of X/O symbols
    constexpr int   SYMBOL_THICK    = 2;                    // line thickness for symbols

    // Colors — retro dark theme, colorblind-friendly (green vs purple)
    constexpr SDL_Color BG          = {45,  45,  48,  255};  // dark grey background
    constexpr SDL_Color GRID        = {80,  80,  85,  255};  // subtle grid lines
    constexpr SDL_Color GRID_EDGE   = {100, 100, 105, 255};  // board edge
    constexpr SDL_Color COORD_TEXT  = {120, 120, 125, 255};  // coordinate numbers
    constexpr SDL_Color STAR_POINT  = {100, 100, 105, 255};  // star point dots

    constexpr SDL_Color BLACK_PIECE = {80,  200, 120, 255};  // green — for X
    constexpr SDL_Color WHITE_PIECE = {180, 100, 220, 255};  // purple — for O

    constexpr SDL_Color CURSOR_BG   = {255, 255, 100, 40};   // yellow highlight
    constexpr SDL_Color CURSOR_EDGE = {255, 255, 100, 160};  // yellow border

    constexpr SDL_Color LAST_MOVE   = {255, 220, 80,  200};  // gold marker for last move
    constexpr SDL_Color WIN_LINE    = {255, 80,  80,  200};  // red for winning line
}

// ── Board renderer ───────────────────────────────────────────
class BoardRenderer {
public:
    void setOrigin(int x, int y) { m_originX = x; m_originY = y; }

    // Convert board position to screen pixel (center of cell)
    void boardToScreen(int bx, int by, int& sx, int& sy) const {
        sx = m_originX + BoardStyle::MARGIN + bx * BoardStyle::CELL_SIZE;
        sy = m_originY + BoardStyle::MARGIN + by * BoardStyle::CELL_SIZE;
    }

    // Convert screen pixel to board position (-1,-1 if outside)
    Position screenToBoard(int sx, int sy) const {
        int bx = (sx - m_originX - BoardStyle::MARGIN + BoardStyle::CELL_SIZE / 2) / BoardStyle::CELL_SIZE;
        int by = (sy - m_originY - BoardStyle::MARGIN + BoardStyle::CELL_SIZE / 2) / BoardStyle::CELL_SIZE;
        if (bx >= 0 && bx < BOARD_SIZE && by >= 0 && by < BOARD_SIZE) {
            return {bx, by};
        }
        return {-1, -1};
    }

    void render(SDL_Renderer* r, const Board& board, Position cursor,
                std::optional<Position> lastBlackMove,
                std::optional<Position> lastWhiteMove,
                std::optional<WinLine> winLine) const
    {
        drawGrid(r);
        drawStarPoints(r);
        drawCursor(r, cursor);
        drawPieces(r, board);
        drawLastMoveMarkers(r, lastBlackMove, lastWhiteMove);
        if (winLine) drawWinLine(r, *winLine);
    }

private:
    // ── Grid ─────────────────────────────────────────────────
    void drawGrid(SDL_Renderer* r) const {
        using namespace BoardStyle;

        // Draw grid lines
        setColor(r, GRID);
        for (int i = 0; i < BOARD_SIZE; i++) {
            int x0, y0, x1, y1;
            // Vertical lines
            boardToScreen(i, 0, x0, y0);
            boardToScreen(i, BOARD_SIZE - 1, x1, y1);
            SDL_RenderLine(r, (float)x0, (float)y0, (float)x1, (float)y1);
            // Horizontal lines
            boardToScreen(0, i, x0, y0);
            boardToScreen(BOARD_SIZE - 1, i, x1, y1);
            SDL_RenderLine(r, (float)x0, (float)y0, (float)x1, (float)y1);
        }

        // Board edge (thicker feel — draw outer rectangle)
        setColor(r, GRID_EDGE);
        int ex0, ey0, ex1, ey1;
        boardToScreen(0, 0, ex0, ey0);
        boardToScreen(BOARD_SIZE - 1, BOARD_SIZE - 1, ex1, ey1);
        SDL_FRect edgeRect = {
            (float)(ex0 - 1), (float)(ey0 - 1),
            (float)(ex1 - ex0 + 2), (float)(ey1 - ey0 + 2)
        };
        SDL_RenderRect(r, &edgeRect);
    }

    // ── Star points (standard 19x19 positions) ──────────────
    void drawStarPoints(SDL_Renderer* r) const {
        using namespace BoardStyle;
        constexpr int stars[] = {3, 9, 15};
        constexpr int DOT_R = 3;

        setColor(r, STAR_POINT);
        for (int sy : stars) {
            for (int sx : stars) {
                int px, py;
                boardToScreen(sx, sy, px, py);
                fillCircle(r, px, py, DOT_R);
            }
        }
    }

    // ── Cursor highlight ─────────────────────────────────────
    void drawCursor(SDL_Renderer* r, Position cur) const {
        if (!cur.isValid()) return;
        using namespace BoardStyle;

        int cx, cy;
        boardToScreen(cur.x, cur.y, cx, cy);
        int half = CELL_SIZE / 2;

        // Filled highlight
        setColor(r, CURSOR_BG);
        SDL_FRect fill = {
            (float)(cx - half), (float)(cy - half),
            (float)CELL_SIZE, (float)CELL_SIZE
        };
        SDL_RenderFillRect(r, &fill);

        // Border
        setColor(r, CURSOR_EDGE);
        SDL_RenderRect(r, &fill);
    }

    // ── Pieces: X and O symbols ──────────────────────────────
    void drawPieces(SDL_Renderer* r, const Board& board) const {
        using namespace BoardStyle;
        for (int y = 0; y < BOARD_SIZE; y++) {
            for (int x = 0; x < BOARD_SIZE; x++) {
                Cell cell = board.at(x, y);
                if (cell == Cell::Empty) continue;

                int px, py;
                boardToScreen(x, y, px, py);

                if (cell == Cell::Black) {
                    drawX(r, px, py, BLACK_PIECE);
                } else {
                    drawO(r, px, py, WHITE_PIECE);
                }
            }
        }
    }

    // Draw X symbol (two crossing lines)
    void drawX(SDL_Renderer* r, int cx, int cy, SDL_Color color) const {
        using namespace BoardStyle;
        setColor(r, color);
        int s = SYMBOL_HALF;
        // Draw thick lines by offsetting
        for (int t = -SYMBOL_THICK / 2; t <= SYMBOL_THICK / 2; t++) {
            SDL_RenderLine(r, (float)(cx - s + t), (float)(cy - s),
                              (float)(cx + s + t), (float)(cy + s));
            SDL_RenderLine(r, (float)(cx + s + t), (float)(cy - s),
                              (float)(cx - s + t), (float)(cy + s));
        }
    }

    // Draw O symbol (circle outline)
    void drawO(SDL_Renderer* r, int cx, int cy, SDL_Color color) const {
        using namespace BoardStyle;
        setColor(r, color);
        int s = SYMBOL_HALF;
        drawCircle(r, cx, cy, s);
        drawCircle(r, cx, cy, s - 1);  // thicker
    }

    // ── Last move markers ────────────────────────────────────
    void drawLastMoveMarkers(SDL_Renderer* r,
                             std::optional<Position> lastBlack,
                             std::optional<Position> lastWhite) const
    {
        using namespace BoardStyle;
        setColor(r, LAST_MOVE);

        auto drawMarker = [&](Position pos) {
            int px, py;
            boardToScreen(pos.x, pos.y, px, py);
            // Small diamond/square marker
            constexpr int M = 3;
            SDL_FRect marker = {
                (float)(px - M), (float)(py - M),
                (float)(M * 2 + 1), (float)(M * 2 + 1)
            };
            SDL_RenderFillRect(r, &marker);
        };

        if (lastBlack && lastBlack->isValid()) drawMarker(*lastBlack);
        if (lastWhite && lastWhite->isValid()) drawMarker(*lastWhite);
    }

    // ── Win line ─────────────────────────────────────────────
    void drawWinLine(SDL_Renderer* r, const WinLine& wl) const {
        using namespace BoardStyle;
        setColor(r, WIN_LINE);
        int x0, y0, x1, y1;
        boardToScreen(wl.start.x, wl.start.y, x0, y0);
        boardToScreen(wl.end.x, wl.end.y, x1, y1);
        for (int t = -2; t <= 2; t++) {
            SDL_RenderLine(r, (float)(x0 + t), (float)y0,
                              (float)(x1 + t), (float)y1);
            SDL_RenderLine(r, (float)x0, (float)(y0 + t),
                              (float)x1, (float)(y1 + t));
        }
    }

    // ── Helpers ──────────────────────────────────────────────
    static void setColor(SDL_Renderer* r, SDL_Color c) {
        SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    }

    // Midpoint circle algorithm
    static void drawCircle(SDL_Renderer* r, int cx, int cy, int radius) {
        int x = radius, y = 0, d = 1 - radius;
        while (x >= y) {
            SDL_RenderPoint(r, (float)(cx + x), (float)(cy + y));
            SDL_RenderPoint(r, (float)(cx - x), (float)(cy + y));
            SDL_RenderPoint(r, (float)(cx + x), (float)(cy - y));
            SDL_RenderPoint(r, (float)(cx - x), (float)(cy - y));
            SDL_RenderPoint(r, (float)(cx + y), (float)(cy + x));
            SDL_RenderPoint(r, (float)(cx - y), (float)(cy + x));
            SDL_RenderPoint(r, (float)(cx + y), (float)(cy - x));
            SDL_RenderPoint(r, (float)(cx - y), (float)(cy - x));
            y++;
            if (d <= 0) {
                d += 2 * y + 1;
            } else {
                x--;
                d += 2 * (y - x) + 1;
            }
        }
    }

    static void fillCircle(SDL_Renderer* r, int cx, int cy, int radius) {
        for (int dy = -radius; dy <= radius; dy++) {
            int dx = (int)SDL_sqrt((double)(radius * radius - dy * dy));
            SDL_RenderLine(r, (float)(cx - dx), (float)(cy + dy),
                              (float)(cx + dx), (float)(cy + dy));
        }
    }

    int m_originX = 0;
    int m_originY = 0;
};

} // namespace Gomoku
