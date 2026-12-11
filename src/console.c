/**
 * @file console.c
 * @brief Win32 CHAR_INFO double-buffered multi-color 4x2 sprite renderer,
 *        pixel-art Main Menu, retro 3-letter arcade high-score entry screen,
 *        and interactive hard-capped input widgets.
 */

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <conio.h>
#include <windows.h>
#include "console.h"
#include "level.h"

/* Background color helper masks */
#define BG_GRAY     BACKGROUND_INTENSITY
#define TILE_BG(c)  ((WORD)(((c) & 0x07) << 4))

/* Off-screen double buffer flushed atomically for zero flicker. */
static CHAR_INFO g_backBuffer[RENDER_HEIGHT][RENDER_WIDTH];

/* Initial console attributes saved in console_init() and restored in console_shutdown(). */
static int g_consoleSaved = 0;
static UINT g_origOutCP = 0;
static UINT g_origInCP = 0;
static WORD g_origAttr = COL_LIGHT_GRAY;
static CONSOLE_CURSOR_INFO g_origCursor;
static int g_origCursorSaved = 0;
static CONSOLE_FONT_INFOEX g_origFont;
static int g_origFontSaved = 0;
static SMALL_RECT g_origWindow;
static COORD g_origBufSize;
static int g_origWindowSaved = 0;

/* ============================================================================
 * Double-Buffer Drawing Primitives
 * ============================================================================ */

/**
 * @brief Writes a single character and Win32 attribute into the back buffer.
 * @param x    [IN] Column coordinate [0..RENDER_WIDTH - 1].
 * @param y    [IN] Row coordinate [0..RENDER_HEIGHT - 1].
 * @param ch   [IN] Unicode glyph to write.
 * @param attr [IN] Win32 color/background attribute.
 */
static void buf_put_char(int x, int y, WCHAR ch, WORD attr)
{
    if (x < 0 || x >= RENDER_WIDTH || y < 0 || y >= RENDER_HEIGHT) {
        return;
    }
    g_backBuffer[y][x].Char.UnicodeChar = ch;
    g_backBuffer[y][x].Attributes = attr;
}

/**
 * @brief Writes a null-terminated ASCII/Latin-1 string into the back buffer.
 * @param x    [IN] Starting column coordinate.
 * @param y    [IN] Row coordinate.
 * @param text [IN] Null-terminated string to render.
 * @param attr [IN] Win32 color/background attribute.
 */
static void buf_put_str(int x, int y, const char *text, WORD attr)
{
    int i;
    if (!text || y < 0 || y >= RENDER_HEIGHT) {
        return;
    }
    for (i = 0; text[i] != '\0' && (x + i) < RENDER_WIDTH; i++) {
        if (x + i >= 0) {
            g_backBuffer[y][x + i].Char.UnicodeChar = (WCHAR)(unsigned char)text[i];
            g_backBuffer[y][x + i].Attributes = attr;
        }
    }
}

/**
 * @brief Writes a null-terminated wide Unicode string into the back buffer.
 * @param x    [IN] Starting column coordinate.
 * @param y    [IN] Row coordinate.
 * @param text [IN] Wide string to write.
 * @param attr [IN] Win32 color attribute.
 */
static void buf_put_wstr(int x, int y, const WCHAR *text, WORD attr)
{
    int i;
    if (!text || y < 0 || y >= RENDER_HEIGHT) {
        return;
    }
    for (i = 0; text[i] != L'\0' && (x + i) < RENDER_WIDTH; i++) {
        if (x + i >= 0) {
            g_backBuffer[y][x + i].Char.UnicodeChar = text[i];
            g_backBuffer[y][x + i].Attributes = attr;
        }
    }
}

/**
 * @brief Fills a rectangular area in the back buffer with a single glyph/color.
 * @param x    [IN] Left column coordinate.
 * @param y    [IN] Top row coordinate.
 * @param w    [IN] Rectangle width in columns.
 * @param h    [IN] Rectangle height in rows.
 * @param ch   [IN] Fill Unicode glyph.
 * @param attr [IN] Win32 color attribute.
 */
static void buf_fill_rect(int x, int y, int w, int h, WCHAR ch, WORD attr)
{
    int r, c;
    for (r = 0; r < h; r++) {
        for (c = 0; c < w; c++) {
            buf_put_char(x + c, y + r, ch, attr);
        }
    }
}

/**
 * @brief Draws a double-line rectangular frame in the back buffer.
 * @param x          [IN] Left column coordinate.
 * @param y          [IN] Top row coordinate.
 * @param w          [IN] Box width (>= 2).
 * @param h          [IN] Box height (>= 2).
 * @param borderAttr [IN] Win32 color attribute for border glyphs.
 */
static void buf_draw_box(int x, int y, int w, int h, WORD borderAttr)
{
    int i;
    if (w < 2 || h < 2) return;
    buf_put_char(x, y, 0x2554, borderAttr);
    buf_put_char(x + w - 1, y, 0x2557, borderAttr);
    buf_put_char(x, y + h - 1, 0x255A, borderAttr);
    buf_put_char(x + w - 1, y + h - 1, 0x255D, borderAttr);
    for (i = 1; i < w - 1; i++) {
        buf_put_char(x + i, y, 0x2550, borderAttr);
        buf_put_char(x + i, y + h - 1, 0x2550, borderAttr);
    }
    for (i = 1; i < h - 1; i++) {
        buf_put_char(x, y + i, 0x2551, borderAttr);
        buf_put_char(x + w - 1, y + i, 0x2551, borderAttr);
    }
}

/**
 * @brief Draws a 4x2 sprite using uniform color attributes for all 8 sub-cells.
 * @param sx   [IN] Left screen column.
 * @param sy   [IN] Top screen row.
 * @param top  [IN] Top 4 Unicode glyphs.
 * @param bot  [IN] Bottom 4 Unicode glyphs.
 * @param attr [IN] Win32 color attribute.
 */
static void buf_put_sprite(int sx, int sy, const WCHAR *top, const WCHAR *bot,
                           WORD attr)
{
    int i;
    for (i = 0; i < TILE_W; i++) {
        buf_put_char(sx + i, sy, top[i], attr);
        buf_put_char(sx + i, sy + 1, bot[i], attr);
    }
}

/**
 * @brief Draws a 4x2 sprite with per-subcell foreground and background colors.
 * @param sx      [IN] Left screen column.
 * @param sy      [IN] Top screen row.
 * @param top     [IN] Top 4 Unicode glyphs.
 * @param topAttr [IN] Top 4 Win32 color attributes.
 * @param bot     [IN] Bottom 4 Unicode glyphs.
 * @param botAttr [IN] Bottom 4 Win32 color attributes.
 */
static void buf_put_sprite_ex(int sx, int sy,
                              const WCHAR top[TILE_W], const WORD topAttr[TILE_W],
                              const WCHAR bot[TILE_W], const WORD botAttr[TILE_W])
{
    int i;
    for (i = 0; i < TILE_W; i++) {
        buf_put_char(sx + i, sy, top[i], topAttr[i]);
        buf_put_char(sx + i, sy + 1, bot[i], botAttr[i]);
    }
}

/**
 * @brief Clears the off-screen back buffer to spaces on a dark background.
 */
static void buf_clear(void)
{
    int r, c;
    for (r = 0; r < RENDER_HEIGHT; r++) {
        for (c = 0; c < RENDER_WIDTH; c++) {
            g_backBuffer[r][c].Char.UnicodeChar = L' ';
            g_backBuffer[r][c].Attributes = (WORD)COL_LIGHT_GRAY;
        }
    }
}

/**
 * @brief Atomically flushes the back buffer to the active console window,
 *        clearing stale printf overhang when transitioning from text screens.
 */
static void buf_flush(void)
{
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    COORD bufSize = { RENDER_WIDTH, RENDER_HEIGHT };
    COORD bufCoord = { 0, 0 };
    SHORT leftCol = 0;
    SHORT topRow = 0;
    SHORT drawW = RENDER_WIDTH;
    SHORT drawH = RENDER_HEIGHT;
    SMALL_RECT region;

    if (GetConsoleScreenBufferInfo(hOut, &csbi)) {
        if (csbi.dwCursorPosition.X != 0 || csbi.dwCursorPosition.Y != 0) {
            console_clear();
            if (!GetConsoleScreenBufferInfo(hOut, &csbi)) {
                csbi.srWindow.Left = 0;
                csbi.srWindow.Top = 0;
                csbi.srWindow.Right = RENDER_WIDTH - 1;
                csbi.srWindow.Bottom = RENDER_HEIGHT - 1;
                csbi.dwSize.X = RENDER_WIDTH;
                csbi.dwSize.Y = RENDER_HEIGHT;
            }
        }

        {
            SHORT winW = (SHORT)(csbi.srWindow.Right - csbi.srWindow.Left + 1);
            SHORT winH = (SHORT)(csbi.srWindow.Bottom - csbi.srWindow.Top + 1);
            if (winW <= 0 || winH <= 0) {
                return;
            }
            leftCol = csbi.srWindow.Left;
            topRow = csbi.srWindow.Top;
            if (leftCol < 0 || leftCol >= csbi.dwSize.X) {
                leftCol = 0;
            }
            if (topRow < 0 || topRow + RENDER_HEIGHT > csbi.dwSize.Y) {
                topRow = 0;
            }
            if (csbi.dwSize.X - leftCol < drawW) {
                drawW = (SHORT)(csbi.dwSize.X - leftCol);
            }
            if (winW < drawW) {
                drawW = winW;
            }
            if (csbi.dwSize.Y - topRow < drawH) {
                drawH = (SHORT)(csbi.dwSize.Y - topRow);
            }
            if (winH < drawH) {
                drawH = winH;
            }
        }
    }

    if (drawW <= 0 || drawH <= 0) {
        return;
    }

    region.Left = leftCol;
    region.Top = topRow;
    region.Right = (SHORT)(leftCol + drawW - 1);
    region.Bottom = (SHORT)(topRow + drawH - 1);

    WriteConsoleOutputW(hOut, &g_backBuffer[0][0], bufSize, bufCoord, &region);
}

/* ============================================================================
 * Multi-Color Animated 4x2 Tile & Entity Sprites
 * ============================================================================ */

/**
 * @brief Renders one 4x2 board tile sprite with optional target-highlight background.
 * @param state     [IN] Read-only GameState.
 * @param r         [IN] Board row [0..BOARD_ROWS - 1].
 * @param c         [IN] Board col [0..BOARD_COLS - 1].
 * @param sx        [IN] Screen X coordinate.
 * @param sy        [IN] Screen Y coordinate.
 * @param aimTarget [IN] Non-zero if Snoopy is currently aiming/facing this tile.
 * @param animFrame [IN] Alternating 0/1 animation phase.
 */
static void draw_tile_sprite(const GameState *state, int r, int c,
                             int sx, int sy, int aimTarget, int animFrame)
{
    int cell = state->board[r][c];
    WORD aimBg = aimTarget ? (WORD)(BACKGROUND_BLUE | BACKGROUND_INTENSITY) : 0;

    switch (cell) {
    case CELL_EMPTY:
        buf_put_sprite(sx, sy, L" \x00B7  ", L"    ", COL_TILE_EMPTY);
        break;

    case CELL_BREAKABLE: {
        WORD bg = aimTarget ? aimBg : TILE_BG(COL_TILE_BREAKABLE);
        WORD edge = (WORD)(COL_YELLOW | bg);
        WORD icon = (WORD)(COL_WHITE | bg);
        const WORD ta[4] = { edge, edge, edge, edge };
        const WORD ba[4] = { edge, icon, icon, edge };
        buf_put_sprite_ex(sx, sy,
                          L"\x2554\x2550\x2550\x2557", ta,
                          L"\x255A\x2660\x2660\x255D", ba);
        break;
    }

    case CELL_PUSH_AUTO: {
        WORD bg = TILE_BG(COL_TILE_SLIDING);
        WORD rim = (WORD)(COL_WHITE | bg);
        WORD arr = (WORD)(COL_YELLOW | bg);
        const WORD ta[4] = { rim, rim, rim, rim };
        const WORD ba[4] = { arr, rim, rim, arr };
        buf_put_sprite_ex(sx, sy,
                          L"\x2554\x2550\x2550\x2557", ta,
                          L"\x25C4\x2550\x2550\x25BA", ba);
        break;
    }

    case CELL_TRAP: {
        WORD bg = TILE_BG(COL_TILE_TRAP);
        const WORD ta[4] = {
            (WORD)(COL_WHITE | bg),
            (WORD)(COL_WHITE | bg),
            (WORD)(COL_WHITE | bg),
            (WORD)(COL_WHITE | bg)
        };
        const WORD ba[4] = {
            (WORD)(COL_YELLOW | bg),
            (WORD)(COL_WHITE | bg),
            (WORD)(COL_WHITE | bg),
            (WORD)(COL_YELLOW | bg)
        };
        buf_put_sprite_ex(sx, sy, L"\x25B2\x25B2\x25B2\x25B2", ta,
                          L"\x2663!!\x2663", ba);
        break;
    }

    case CELL_WALL: {
        const WCHAR top[4] = { 0x250C, 0x2500, 0x2500, 0x2510 };
        const WCHAR bot[4] = { 0x2514, 0x2500, 0x2500, 0x2518 };
        const WORD ta[4] = {
            (WORD)(COL_WHITE | BG_GRAY),
            (WORD)(COL_WHITE | BG_GRAY),
            (WORD)(COL_LIGHT_GRAY | BG_GRAY),
            (WORD)(COL_TILE_WALL | BG_GRAY)
        };
        const WORD ba[4] = {
            (WORD)(COL_LIGHT_GRAY | BG_GRAY),
            (WORD)(COL_TILE_WALL | BG_GRAY),
            (WORD)(COL_TILE_WALL | BG_GRAY),
            (WORD)(COL_TILE_WALL | BG_GRAY)
        };
        buf_put_sprite_ex(sx, sy, top, ta, bot, ba);
        break;
    }

    case CELL_BLINK:
        if (state->blinkVisible) {
            const WCHAR top[4] = { 0x2591, 0x2592, 0x2592, 0x2591 };
            const WCHAR bot[4] = { 0x2591, 0x25D9, 0x25D9, 0x2591 };
            buf_put_sprite(sx, sy, top, bot,
                           (WORD)(COL_WHITE | TILE_BG(COL_TILE_BLINK)));
        } else {
            buf_put_sprite(sx, sy, L"\x00B7  \x00B7", L"\x00B7  \x00B7",
                           COL_TILE_EMPTY);
        }
        break;

    case CELL_PUSH_ONCE:
        if (state->pushUsed[r][c]) {
            const WCHAR solid[4] = { 0x2593, 0x2593, 0x2593, 0x2593 };
            buf_put_sprite(sx, sy, solid, solid,
                           (WORD)(COL_DARK_GRAY | TILE_BG(COL_TILE_PUSH_LOCK)));
        } else {
            WORD bg = TILE_BG(COL_TILE_PUSH_ONCE);
            const WORD ta[4] = {
                (WORD)(COL_WHITE | bg),
                (WORD)(COL_WHITE | bg),
                (WORD)(COL_WHITE | bg),
                (WORD)(COL_WHITE | bg)
            };
            const WORD ba[4] = {
                (WORD)(COL_WHITE | bg),
                (WORD)(COL_YELLOW | bg),
                (WORD)(COL_YELLOW | bg),
                (WORD)(COL_WHITE | bg)
            };
            buf_put_sprite_ex(sx, sy,
                              L"\x2554\x2550\x2550\x2557", ta,
                              L"\x255A\x25AC\x25AC\x255D", ba);
        }
        break;

    case CELL_BIRD: {
        const WCHAR *top = animFrame ? L" \x2580\x2588\x25BA" : L" \x2584\x2588\x25BA";
        const WCHAR *bot = animFrame ? L" \x2584\x2588\x2588" : L" \x2580\x2588\x2588";
        const WORD ta[4] = { COL_LIGHT_GRAY, COL_TILE_BIRD, COL_TILE_BIRD, COL_RED };
        const WORD ba[4] = { COL_LIGHT_GRAY, COL_TILE_BIRD, COL_TILE_BIRD, COL_TILE_BIRD };
        buf_put_sprite_ex(sx, sy, top, ta, bot, ba);
        break;
    }

    case CELL_SURPRISE: {
        WORD bg = aimTarget ? aimBg : TILE_BG(COL_TILE_SURPRISE);
        WORD rim = (WORD)((animFrame ? COL_CYAN : COL_YELLOW) | bg);
        WORD sym = (WORD)((animFrame ? COL_YELLOW : COL_WHITE) | bg);
        const WORD ta[4] = { rim, sym, sym, rim };
        const WORD ba[4] = { rim, sym, sym, rim };
        if (animFrame) {
            buf_put_sprite_ex(sx, sy, L"\x2554\x2666\x2666\x2557", ta,
                              L"\x255A??\x255D", ba);
        } else {
            buf_put_sprite_ex(sx, sy, L"\x2554??\x2557", ta,
                              L"\x255A\x2666\x2666\x255D", ba);
        }
        break;
    }

    case CELL_PORTAL_A:
    case CELL_PORTAL_B: {
        WORD ring = (WORD)((animFrame ? COL_WHITE : COL_TILE_PORTAL) | BACKGROUND_BLUE);
        WORD core = (WORD)((animFrame ? COL_TILE_PORTAL : COL_YELLOW) | BACKGROUND_BLUE);
        const WORD a[4] = { ring, core, core, ring };
        if (animFrame) {
            buf_put_sprite_ex(sx, sy, L"\x2554\x25CB\x25CB\x2557", a,
                              L"\x255A\x25CB\x25CB\x255D", a);
        } else {
            buf_put_sprite_ex(sx, sy, L"\x2554\x25CE\x25CE\x2557", a,
                              L"\x255A\x25CE\x25CE\x255D", a);
        }
        break;
    }

    case CELL_BOSS_CAGE: {
        WORD bg = TILE_BG(COL_TILE_CAGE);
        const WORD a[4] = {
            (WORD)(COL_RED | bg),
            (WORD)(COL_YELLOW | bg),
            (WORD)(COL_YELLOW | bg),
            (WORD)(COL_RED | bg)
        };
        buf_put_sprite_ex(sx, sy, L"\x2551##\x2551", a, L"\x2551##\x2551", a);
        break;
    }

    default:
        buf_put_sprite(sx, sy, L"    ", L"    ", COL_LIGHT_GRAY);
        break;
    }
}

/**
 * @brief Renders Snoopy's 4x2 sprite, showing a flashing Shield aura when active.
 * @param sx        [IN] Screen X coordinate.
 * @param sy        [IN] Screen Y coordinate.
 * @param state     [IN] Read-only GameState (checked for shieldTimerMs).
 * @param animFrame [IN] Alternating 0/1 animation phase.
 */
static void draw_snoopy_sprite(int sx, int sy, const GameState *state, int animFrame)
{
    int shielded = (state->shieldTimerMs > 0);
    /* Flash aura during final 1.5 seconds of shield as warning. */
    int shieldBlink = shielded && (state->shieldTimerMs <= 1500) && animFrame;
    WORD bg = (shielded && !shieldBlink) ? (WORD)BACKGROUND_BLUE : 0;
    WORD white = (WORD)((shielded ? COL_TILE_SHIELDED : COL_TILE_SNOOPY) | bg);
    WORD ear   = (WORD)((shielded ? COL_CYAN   : COL_DARK_GRAY) | bg);
    WORD collar = (WORD)((shielded ? COL_TILE_SNOOPY : COL_RED) | bg);

    const WCHAR top[4] = { L' ', 0x2584, 0x263A, 0x2584 };
    const WCHAR bot[4] = { L' ', 0x2590, 0x2588, 0x258C };
    const WORD ta[4]   = { bg, ear, white, ear };
    const WORD ba[4]   = { bg, white, collar, white };

    buf_put_sprite_ex(sx, sy, top, ta, bot, ba);
}

/**
 * @brief Renders The Red Baron Boss sprite (with white/red flash on damage).
 * @param sx        [IN] Screen X coordinate.
 * @param sy        [IN] Screen Y coordinate.
 * @param boss      [IN] Read-only BossState.
 * @param animFrame [IN] Alternating 0/1 animation phase for propeller spin.
 */
static void draw_boss_sprite(int sx, int sy, const BossState *boss, int animFrame)
{
    if (boss->flashTimerMs > 0) {
        buf_put_sprite(sx, sy, L"\x2584RR\x2584", L"\x25C4\x2588\x2588\x25BA",
                       (WORD)(COL_WHITE | BACKGROUND_RED));
        return;
    }
    {
        const WORD ta[4] = { COL_TILE_BOSS, COL_YELLOW, COL_YELLOW, COL_TILE_BOSS };
        const WORD ba[4] = { COL_TILE_BOSS, COL_WHITE, COL_TILE_BOSS, COL_TILE_BOSS };
        const WCHAR *bot = animFrame ? L"\x25C4\x2502\x2588\x25BA" : L"\x25C4\x2500\x2588\x25BA";
        buf_put_sprite_ex(sx, sy, L"\x2584RR\x2584", ta, bot, ba);
    }
}

/**
 * @brief Renders a diagonal bouncing cannonball sprite (solid cyan when frozen).
 * @param sx        [IN] Screen X coordinate.
 * @param sy        [IN] Screen Y coordinate.
 * @param frozen    [IN] Non-zero if Freeze Clock power-up is active.
 * @param animFrame [IN] Alternating 0/1 shimmer phase.
 */
static void draw_ball_sprite(int sx, int sy, int frozen, int animFrame)
{
    if (frozen) {
        buf_put_sprite(sx, sy, L"\x2584\x2588\x2588\x2584",
                       L"\x2580\x2588\x2588\x2580", COL_CYAN);
    } else if (animFrame) {
        const WORD a[4] = { COL_TILE_BALL, COL_CYAN, COL_CYAN, COL_TILE_BALL };
        buf_put_sprite_ex(sx, sy, L"\x2584\x2593\x2593\x2584", a,
                          L"\x2580\x2593\x2593\x2580", a);
    } else {
        const WORD a[4] = { COL_TILE_BALL, COL_WHITE, COL_CYAN, COL_TILE_BALL };
        buf_put_sprite_ex(sx, sy, L"\x2584\x2588\x2588\x2584", a,
                          L"\x2580\x2588\x2588\x2580", a);
    }
}

/**
 * @brief Renders one horizontal perimeter timer bar (20 segments, 4 chars each).
 * @param startX         [IN] Leftmost X coordinate of the 20-segment strip.
 * @param y              [IN] Screen row coordinate.
 * @param baseSeg        [IN] Starting segment index (0 for top, 30 for bottom).
 * @param reverse        [IN] Non-zero if segments count down right-to-left.
 * @param activeSegments [IN] Number of remaining active timer segments [0..60].
 * @param activeColor    [IN] Color of active timer segments.
 */
static void draw_h_timer_bar(int startX, int y, int baseSeg, int reverse,
                             int activeSegments, WORD activeColor)
{
    int i, k;
    for (i = 0; i < 20; i++) {
        int segIdx = baseSeg + (reverse ? (19 - i) : i);
        int x = startX + i * TILE_W;
        WCHAR ch = (segIdx < activeSegments) ? GLYPH_TIMER_SEG : 0x2500;
        WORD col = (segIdx < activeSegments) ? activeColor : COL_DARK_GRAY;
        for (k = 0; k < TILE_W; k++) {
            buf_put_char(x + k, y, ch, col);
        }
    }
}

/**
 * @brief Renders one vertical perimeter timer bar (10 segments, 2x2 chars each).
 * @param x              [IN] Left X coordinate of the 2-char border column.
 * @param startY         [IN] Topmost Y coordinate of the 10-segment strip.
 * @param baseSeg        [IN] Starting segment index (20 for right, 50 for left).
 * @param reverse        [IN] Non-zero if segments count down bottom-to-top.
 * @param lineOnRight    [IN] Non-zero to draw depleted pipe on x+1 instead of x.
 * @param activeSegments [IN] Number of remaining active timer segments [0..60].
 * @param activeColor    [IN] Color of active timer segments.
 */
static void draw_v_timer_bar(int x, int startY, int baseSeg, int reverse,
                             int lineOnRight, int activeSegments, WORD activeColor)
{
    int i;
    for (i = 0; i < 10; i++) {
        int segIdx = baseSeg + (reverse ? (9 - i) : i);
        int y = startY + i * TILE_H;
        if (segIdx < activeSegments) {
            buf_put_char(x, y, GLYPH_TIMER_SEG, activeColor);
            buf_put_char(x + 1, y, GLYPH_TIMER_SEG, activeColor);
            buf_put_char(x, y + 1, GLYPH_TIMER_SEG, activeColor);
            buf_put_char(x + 1, y + 1, GLYPH_TIMER_SEG, activeColor);
        } else {
            WCHAR leftCh = lineOnRight ? L' ' : 0x2551;
            WCHAR rightCh = lineOnRight ? 0x2551 : L' ';
            buf_put_char(x, y, leftCh, COL_DARK_GRAY);
            buf_put_char(x + 1, y, rightCh, COL_DARK_GRAY);
            buf_put_char(x, y + 1, leftCh, COL_DARK_GRAY);
            buf_put_char(x + 1, y + 1, rightCh, COL_DARK_GRAY);
        }
    }
}

/**
 * @brief Draws the 60-segment Game Boy-style countdown perimeter around the arena.
 * @param state     [IN] Current GameState.
 * @param animFrame [IN] Current 2-frame animation toggle (0 or 1).
 */
static void draw_perimeter_timer(const GameState *state, int animFrame)
{
    int secLeft = (state->remainingMs + 999) / 1000;
    int activeSegments;
    WORD activeColor;
    int innerX = ARENA_OFFSET_X + 2;
    int innerY = ARENA_OFFSET_Y + 1;
    int rightX = innerX + BOARD_COLS * TILE_W;
    int botY   = innerY + BOARD_ROWS * TILE_H;

    if (secLeft < 0) secLeft = 0;
    if (secLeft > LEVEL_TIME_SEC) secLeft = LEVEL_TIME_SEC;

    activeSegments = (secLeft * PERIMETER_SEGMENTS + LEVEL_TIME_SEC - 1) / LEVEL_TIME_SEC;
    if (activeSegments > PERIMETER_SEGMENTS) activeSegments = PERIMETER_SEGMENTS;
    if (state->freezeTimerMs > 0) {
        activeColor = (state->freezeTimerMs <= 1500 && animFrame) ? COL_WHITE : COL_CYAN;
    } else if (secLeft > 60) {
        activeColor = COL_GREEN;
    } else if (secLeft > 24) {
        activeColor = COL_YELLOW;
    } else {
        activeColor = COL_RED;
    }

    buf_put_char(ARENA_OFFSET_X, ARENA_OFFSET_Y, 0x2554, COL_DARK_GRAY);
    buf_put_char(ARENA_OFFSET_X + 1, ARENA_OFFSET_Y, 0x2550, COL_DARK_GRAY);
    buf_put_char(rightX, ARENA_OFFSET_Y, 0x2550, COL_DARK_GRAY);
    buf_put_char(rightX + 1, ARENA_OFFSET_Y, 0x2557, COL_DARK_GRAY);
    buf_put_char(ARENA_OFFSET_X, botY, 0x255A, COL_DARK_GRAY);
    buf_put_char(ARENA_OFFSET_X + 1, botY, 0x2550, COL_DARK_GRAY);
    buf_put_char(rightX, botY, 0x2550, COL_DARK_GRAY);
    buf_put_char(rightX + 1, botY, 0x255D, COL_DARK_GRAY);

    draw_h_timer_bar(innerX, ARENA_OFFSET_Y, 0, 0, activeSegments, activeColor);
    draw_v_timer_bar(rightX, innerY, 20, 0, 1, activeSegments, activeColor);
    draw_h_timer_bar(innerX, botY, 30, 1, activeSegments, activeColor);
    draw_v_timer_bar(ARENA_OFFSET_X, innerY, 50, 1, 0, activeSegments, activeColor);
}

/* ============================================================================
 * Console Lifecycle & Input
 * ============================================================================ */

/**
 * @brief Reads the trailing scan code for a 0x00/0xE0 extended key without
 *        blocking if no second byte is queued in the input buffer.
 * @return Scan code byte, or 0 if unavailable.
 */
static int read_extended_code(void)
{
    return _kbhit() ? _getch() : 0;
}

void console_init(void)
{
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    CONSOLE_FONT_INFOEX cfi;

    g_origOutCP = GetConsoleOutputCP();
    g_origInCP = GetConsoleCP();
    g_origCursorSaved = 0;
    g_origFontSaved = 0;
    g_origWindowSaved = 0;

    if (hOut != INVALID_HANDLE_VALUE) {
        if (GetConsoleCursorInfo(hOut, &g_origCursor)) {
            g_origCursorSaved = 1;
        }
        if (GetConsoleScreenBufferInfo(hOut, &csbi)) {
            g_origAttr = csbi.wAttributes;
            g_origWindow = csbi.srWindow;
            g_origBufSize = csbi.dwSize;
            g_origWindowSaved = 1;
        }
    }
    g_consoleSaved = 1;

    SetConsoleOutputCP(850);
    SetConsoleCP(850);
    SetConsoleTitleW(L"Snoopy's Revenge");
    console_set_cursor_visible(0);

    memset(&cfi, 0, sizeof(cfi));
    cfi.cbSize = sizeof(cfi);
    if (hOut != INVALID_HANDLE_VALUE &&
        GetCurrentConsoleFontEx(hOut, FALSE, &cfi) && cfi.dwFontSize.Y < 22) {
        g_origFont = cfi;
        g_origFontSaved = 1;
        cfi.dwFontSize.Y = 22;
        cfi.dwFontSize.X = 10;
        wcscpy(cfi.FaceName, L"Consolas");
        SetCurrentConsoleFontEx(hOut, FALSE, &cfi);
    }

    if (hOut != INVALID_HANDLE_VALUE && GetConsoleScreenBufferInfo(hOut, &csbi)) {
        COORD largest = GetLargestConsoleWindowSize(hOut);
        SHORT needW = (largest.X >= RENDER_WIDTH) ? RENDER_WIDTH : largest.X;
        SHORT needH = (largest.Y >= RENDER_HEIGHT + 1) ? (RENDER_HEIGHT + 1) : largest.Y;
        COORD targetBuf = csbi.dwSize;

        if (targetBuf.X < needW) targetBuf.X = needW;
        if (targetBuf.Y < needH) targetBuf.Y = needH;
        SetConsoleScreenBufferSize(hOut, targetBuf);

        if ((csbi.srWindow.Right - csbi.srWindow.Left + 1) < needW ||
            (csbi.srWindow.Bottom - csbi.srWindow.Top + 1) < needH) {
            SMALL_RECT win = { 0, 0, (SHORT)(needW - 1), (SHORT)(needH - 1) };
            SetConsoleWindowInfo(hOut, TRUE, &win);
        }
    }

    audio_init();
}

void console_shutdown(void)
{
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    audio_shutdown();

    if (!g_consoleSaved) {
        return;
    }
    g_consoleSaved = 0;

    if (g_origOutCP != 0) {
        SetConsoleOutputCP(g_origOutCP);
    }
    if (g_origInCP != 0) {
        SetConsoleCP(g_origInCP);
    }
    if (hOut != INVALID_HANDLE_VALUE) {
        if (g_origFontSaved) {
            SetCurrentConsoleFontEx(hOut, FALSE, &g_origFont);
        }
        if (g_origWindowSaved) {
            CONSOLE_SCREEN_BUFFER_INFO cur;
            SetConsoleTextAttribute(hOut, g_origAttr);
            if (g_origBufSize.X > 0 && g_origBufSize.Y > 0 &&
                GetConsoleScreenBufferInfo(hOut, &cur)) {
                SMALL_RECT shrunk = g_origWindow;
                if (shrunk.Right >= cur.dwSize.X) shrunk.Right = (SHORT)(cur.dwSize.X - 1);
                if (shrunk.Bottom >= cur.dwSize.Y) shrunk.Bottom = (SHORT)(cur.dwSize.Y - 1);
                SetConsoleWindowInfo(hOut, TRUE, &shrunk);
                SetConsoleScreenBufferSize(hOut, g_origBufSize);
                SetConsoleWindowInfo(hOut, TRUE, &g_origWindow);
            }
        }
        if (g_origCursorSaved) {
            SetConsoleCursorInfo(hOut, &g_origCursor);
        }
    }
}

void console_clear(void)
{
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    COORD home = { 0, 0 };
    DWORD cells, written;

    fflush(stdout);
    if (!GetConsoleScreenBufferInfo(hOut, &csbi)) {
        system("cls");
        return;
    }

    cells = (DWORD)csbi.dwSize.X * (DWORD)csbi.dwSize.Y;
    FillConsoleOutputCharacterW(hOut, L' ', cells, home, &written);
    FillConsoleOutputAttribute(hOut, (WORD)COL_LIGHT_GRAY, cells, home, &written);
    SetConsoleCursorPosition(hOut, home);
}

void console_set_color(int color)
{
    fflush(stdout);
    SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), (WORD)color);
}

void console_set_cursor_visible(int visible)
{
    CONSOLE_CURSOR_INFO info;
    info.dwSize = 20;
    info.bVisible = visible ? TRUE : FALSE;
    SetConsoleCursorInfo(GetStdHandle(STD_OUTPUT_HANDLE), &info);
}

InputAction console_poll_action(void)
{
    int ch;
    if (!_kbhit()) {
        return ACT_NONE;
    }

    ch = _getch();
    if (ch == 0 || ch == 224) {
        int ext = read_extended_code();
        switch (ext) {
        case 72: return ACT_UP;
        case 80: return ACT_DOWN;
        case 75: return ACT_LEFT;
        case 77: return ACT_RIGHT;
        case KEY_F5_SCAN: return ACT_SAVE;
        default: return ACT_NONE;
        }
    }

    ch = tolower((unsigned char)ch);
    switch (ch) {
    case 'w': return ACT_UP;
    case 's': return ACT_DOWN;
    case 'a': return ACT_LEFT;
    case 'd': return ACT_RIGHT;
    case KEY_SPACE:
    case KEY_BREAK_ALT: return ACT_BREAK;
    case KEY_FIRE: return ACT_FIRE;
    case KEY_PAUSE: return ACT_PAUSE;
    case KEY_MUTE: return ACT_MUTE;
    case KEY_SAVE_ALT: return ACT_SAVE;
    case KEY_ESC: return ACT_QUIT;
    default: return ACT_NONE;
    }
}

MenuKey console_read_menu_key(void)
{
    int ch;
    fflush(stdout);
    ch = _getch();

    if (ch == 0 || ch == 224) {
        int ext = read_extended_code();
        switch (ext) {
        case 72: return MKEY_UP;
        case 80: return MKEY_DOWN;
        default: return MKEY_NONE;
        }
    }

    switch (ch) {
    case '\r':
    case '\n':
    case ' ':
        return MKEY_SELECT;
    case KEY_ESC:
        return MKEY_BACK;
    case '1':
    case '&':
        return MKEY_NUM_1;
    case '2':
    case 0x82:
    case 0xE9:
        return MKEY_NUM_2;
    case '3':
    case '"':
        return MKEY_NUM_3;
    case '4':
    case '\'':
        return MKEY_NUM_4;
    case '5':
    case '(':
        return MKEY_NUM_5;
    case '6':
    case '-':
        return MKEY_NUM_6;
    case '7':
    case 0x8A:
    case 0xE8:
        return MKEY_NUM_7;
    default:
        break;
    }

    ch = tolower((unsigned char)ch);
    if (ch == 'w' || ch == 'z') return MKEY_UP;
    if (ch == 's') return MKEY_DOWN;
    if (ch == 'm') return MKEY_MUTE;
    return MKEY_NONE;
}

void console_flush_input(void)
{
    while (_kbhit()) {
        (void)_getch();
    }
}

int console_wait_key(void)
{
    int ch;
    fflush(stdout);
    console_flush_input();
    ch = _getch();
    if (ch == 0 || ch == 224) {
        (void)read_extended_code();
        return 0;
    }
    return tolower((unsigned char)ch);
}

/**
 * @brief Redraws the interactive text field and updates wrapped cursor position.
 * @param hOut      [IN] Standard output console handle.
 * @param startPos  [IN] Screen coordinates where the field begins.
 * @param buf       [IN] Current text buffer.
 * @param len       [IN] Current text length.
 * @param maxLen    [IN] Maximum allowed character count.
 * @param showSlots [IN] Non-zero to render "[____] (len/maxLen)" slot style.
 */
static void redraw_input_field(HANDLE hOut, COORD startPos, const char *buf,
                               int len, int maxLen, int showSlots)
{
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    SHORT bufW = RENDER_WIDTH;
    SHORT maxY = RENDER_HEIGHT - 1;
    int offsetX;
    int totalX;
    int i;
    COORD cursorPos = startPos;

    if (GetConsoleScreenBufferInfo(hOut, &csbi)) {
        if (csbi.dwSize.X > 0) bufW = csbi.dwSize.X;
        if (csbi.dwSize.Y > 0) maxY = (SHORT)(csbi.dwSize.Y - 1);
    }

    SetConsoleCursorPosition(hOut, startPos);
    if (showSlots) {
        console_set_color(COL_YELLOW);
        putchar('[');
        console_set_color(COL_WHITE);
        for (i = 0; i < maxLen; i++) {
            putchar(i < len ? buf[i] : '_');
        }
        console_set_color(COL_YELLOW);
        putchar(']');
        console_set_color(COL_DARK_GRAY);
        printf(" (%d/%d)  ", len, maxLen);
        offsetX = 1 + len;
    } else {
        console_set_color(COL_WHITE);
        for (i = 0; i < len; i++) {
            putchar(buf[i]);
        }
        for (i = len; i < maxLen + 2; i++) {
            putchar(' ');
        }
        offsetX = len;
    }

    totalX = (int)startPos.X + offsetX;
    cursorPos.Y = (SHORT)(startPos.Y + totalX / bufW);
    if (cursorPos.Y > maxY) {
        cursorPos.Y = maxY;
    }
    cursorPos.X = (SHORT)(totalX % bufW);

    fflush(stdout);
    SetConsoleCursorPosition(hOut, cursorPos);
}

int console_read_field(const char *prompt, char *outBuf, int maxLen,
                       int alnumOnly, int showSlots)
{
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    COORD startPos = { 0, 0 };
    int len = 0;

    if (!outBuf || maxLen <= 0) {
        return 0;
    }
    outBuf[0] = '\0';

    console_flush_input();

    console_set_color(COL_WHITE);
    if (prompt) {
        printf("%s", prompt);
    }
    fflush(stdout);

    if (GetConsoleScreenBufferInfo(hOut, &csbi)) {
        startPos = csbi.dwCursorPosition;
    }

    console_set_cursor_visible(1);
    redraw_input_field(hOut, startPos, outBuf, len, maxLen, showSlots);

    while (1) {
        int ch = _getch();
        if (ch == 0 || ch == 224) {
            (void)read_extended_code();
            continue;
        }
        if (ch == KEY_ESC) {
            outBuf[0] = '\0';
            console_set_cursor_visible(0);
            printf("\n");
            return 0;
        }
        if (ch == '\r' || ch == '\n') {
            outBuf[len] = '\0';
            console_set_cursor_visible(0);
            printf("\n");
            return 1;
        }
        if (ch == 8 || ch == 127) {
            if (len > 0) {
                outBuf[--len] = '\0';
                redraw_input_field(hOut, startPos, outBuf, len, maxLen, showSlots);
            }
            continue;
        }
        if (ch >= 32 && ch <= 126) {
            int allowed = alnumOnly
                          ? (isalnum((unsigned char)ch) || ch == '_' || ch == '-')
                          : 1;
            if (allowed && len < maxLen) {
                outBuf[len++] = (char)ch;
                outBuf[len] = '\0';
                redraw_input_field(hOut, startPos, outBuf, len, maxLen, showSlots);
            }
        }
    }
}

/* ============================================================================
 * Double-Buffered Screens: Pixel-Art Main Menu, Game, Visual Guide, Arcade
 * ============================================================================ */

void console_render_main_menu(int selected, int soundMuted)
{
    static const char * const options[7] = {
        "Start New Game",
        "Load Saved Game",
        "Game Rules & Visual Guide",
        "Jump to Level via Password",
        "High Scores",
        "Seed Level Generator",
        "Quit"
    };
    int i;

    buf_clear();
    buf_draw_box(1, 0, RENDER_WIDTH - 2, RENDER_HEIGHT, COL_BLUE);

    /* Title Banner (83 chars wide centered inside box 1..86) */
    buf_put_str(2, 1, "  ____                              _       ____", COL_YELLOW);
    buf_put_str(2, 2, " / ___| _ __   ___   ___  _ __  _   _( )___  |  _ \\ _____   _____ _ __   __ _  ___", COL_YELLOW);
    buf_put_str(2, 3, " \\___ \\| '_ \\ / _ \\ / _ \\| '_ \\| | | |// __| | |_) / _ \\ \\ / / _ \\ '_ \\ / _` |/ _ \\", COL_YELLOW);
    buf_put_str(2, 4, "  ___) | | | | (_) | (_) | |_) | |_| | \\__ \\ |  _ <  __/\\ V /  __/ | | | (_| |  __/", COL_BROWN);
    buf_put_str(2, 5, " |____/|_| |_|\\___/ \\___/| .__/ \\__, | |___/ |_| \\_\\___| \\_/ \\___|_| |_|\\__, |\\___|", COL_BROWN);
    buf_put_str(2, 6, "                         |_|    |___/                                   |___/", COL_BROWN);
    buf_put_str(22, 7, "Rescue Woodstock & Defeat The Red Baron!", COL_CYAN);

    /* Pixel-Art Scene on Left: Woodstock on Red Doghouse + Snoopy on Grass */
    /* Woodstock perched on roof */
    buf_put_wstr(14, 10, L"\x2584\x2588\x25BA", COL_YELLOW);
    buf_put_char(16, 10, 0x25BA, COL_RED);
    buf_put_wstr(14, 11, L"\x2580\x2588\x2588", COL_YELLOW);
    /* Red sloped doghouse roof */
    buf_fill_rect(10, 12, 12, 1, 0x2584, COL_RED);
    buf_fill_rect(8,  13, 16, 1, 0x2588, COL_RED);
    buf_fill_rect(6,  14, 20, 1, 0x2588, COL_DARK_RED);
    /* Doghouse walls & dark doorway */
    for (i = 15; i <= 19; i++) {
        buf_fill_rect(8, i, 5, 1, 0x2588, COL_RED);
        buf_fill_rect(13, i, 6, 1, L' ', (WORD)COL_BLACK);
        buf_fill_rect(19, i, 5, 1, 0x2588, COL_RED);
    }
    buf_fill_rect(13, 15, 6, 1, 0x2580, COL_DARK_RED);
    /* Snoopy standing next to doghouse */
    buf_put_char(27, 17, 0x2584, COL_DARK_GRAY);
    buf_put_char(28, 17, 0x263A, COL_WHITE);
    buf_put_char(29, 17, 0x2584, COL_DARK_GRAY);
    buf_put_char(27, 18, 0x2590, COL_WHITE);
    buf_put_char(28, 18, 0x2588, COL_RED);
    buf_put_char(29, 18, 0x258C, COL_WHITE);
    buf_put_wstr(27, 19, L"\x2580 \x2580", COL_WHITE);
    /* Green lawn ground */
    buf_fill_rect(5, 20, 29, 1, 0x2593, COL_GREEN);
    buf_fill_rect(5, 21, 29, 1, 0x2591, COL_DARK_GREEN);

    /* Right Panel: Clean evenly spaced Menu Selection Box (rows 10,12,14,16,18,20,22) */
    buf_draw_box(39, 9, 44, 15, COL_DARK_GRAY);
    for (i = 0; i < 7; i++) {
        int rowY = 10 + i * 2;
        char rowTxt[40];
        if (i == selected) {
            buf_fill_rect(41, rowY, 40, 1, L' ', (WORD)(COL_YELLOW | BACKGROUND_BLUE));
            snprintf(rowTxt, sizeof(rowTxt), " >>  %-32s", options[i]);
            buf_put_str(41, rowY, rowTxt, (WORD)(COL_YELLOW | BACKGROUND_BLUE));
        } else {
            snprintf(rowTxt, sizeof(rowTxt), "     %-32s", options[i]);
            buf_put_str(41, rowY, rowTxt, COL_WHITE);
        }
    }

    buf_put_str(5, 24,
                soundMuted ? "[M] Music & Sound: OFF" : "[M] Music & Sound: ON ",
                soundMuted ? COL_DARK_GRAY : COL_CYAN);

    buf_flush();
}

void console_render_game(const GameState *state)
{
    char line[128];
    const char *diffLabel = (state->difficulty == DIFF_HARDCORE) ? "Hardcore" : "Normal";
    int secLeft = (state->remainingMs + 999) / 1000;
    int targetRow = state->snoopy.row;
    int targetCol = state->snoopy.col;
    int innerX = ARENA_OFFSET_X + 2;
    int innerY = ARENA_OFFSET_Y + 1;
    int animFrame = (int)((GetTickCount64() / 320) & 1);
    int r, c, k;

    if (secLeft < 0) secLeft = 0;

    buf_clear();

    /* Row 0: Level Name, Level #, Mode, and Score */
    if (state->isSeedLevel) {
        snprintf(line, sizeof(line),
                 "  Seed: %-12s (Custom Level)   |  Mode: %-8s  |  Score: %06d",
                 state->seedString, diffLabel, state->totalScore);
    } else {
        snprintf(line, sizeof(line),
                 "  Level %d/%d: %-24s  |  Mode: %-8s  |  Score: %06d",
                 state->levelIndex, CAMPAIGN_LEVEL_COUNT,
                 level_get_title(state->levelIndex), diffLabel, state->totalScore);
    }
    buf_put_str(0, 0, line, COL_YELLOW);

    /* Row 1: Lives, Time, Birds, Sound */
    {
        char hearts[16];
        int hIdx = 0;
        for (k = 0; k < state->lives && hIdx < 12; k++) {
            hearts[hIdx++] = '*';
            if (k + 1 < state->lives) hearts[hIdx++] = ' ';
        }
        hearts[hIdx] = '\0';
        snprintf(line, sizeof(line),
                 "  Lives: %d [%-9s]   |   Time: %3ds   |   Birds: %d/%d   |   Sound: %s",
                 state->lives, hearts, secLeft,
                 BIRDS_PER_LEVEL - state->birdsRemaining, BIRDS_PER_LEVEL,
                 state->soundMuted ? "OFF" : "ON ");
        buf_put_str(0, 1, line, COL_WHITE);
    }

    /* Row 2: Shown ONLY when Boss is active OR at least one Power-Up is active! */
    if (state->boss.active || state->attackCharges > 0 ||
        state->shieldTimerMs > 0 || state->freezeTimerMs > 0 ||
        state->hasteTimerMs > 0) {
        char status[84];
        status[0] = '\0';
        if (state->boss.active) {
            snprintf(status, sizeof(status), "  RED BARON HP: %d/%d  |  ATK Shots [F]: %d  ",
                     state->boss.hp, state->boss.maxHp, state->attackCharges);
        } else {
            snprintf(status, sizeof(status), "  Active Effects: ");
        }
        if (state->shieldTimerMs > 0) {
            char tmp[24];
            snprintf(tmp, sizeof(tmp), "[SHIELD %ds] ", (state->shieldTimerMs + 999) / 1000);
            strncat(status, tmp, sizeof(status) - strlen(status) - 1);
        }
        if (state->freezeTimerMs > 0) {
            char tmp[24];
            snprintf(tmp, sizeof(tmp), "[FREEZE %ds] ", (state->freezeTimerMs + 999) / 1000);
            strncat(status, tmp, sizeof(status) - strlen(status) - 1);
        }
        if (state->hasteTimerMs > 0) {
            char tmp[24];
            snprintf(tmp, sizeof(tmp), "[BALL HASTE %ds] ", (state->hasteTimerMs + 999) / 1000);
            strncat(status, tmp, sizeof(status) - strlen(status) - 1);
        }
        buf_put_str(0, 2, status, state->boss.active ? COL_RED : COL_CYAN);
    }

    if (state->facing == DIR_UP) targetRow--;
    else if (state->facing == DIR_RIGHT) targetCol++;
    else if (state->facing == DIR_DOWN) targetRow++;
    else if (state->facing == DIR_LEFT) targetCol--;

    draw_perimeter_timer(state, animFrame);

    for (r = 0; r < BOARD_ROWS; r++) {
        for (c = 0; c < BOARD_COLS; c++) {
            int sx = innerX + c * TILE_W;
            int sy = innerY + r * TILE_H;
            int aimTarget = (r == targetRow && c == targetCol);

            draw_tile_sprite(state, r, c, sx, sy, aimTarget, animFrame);

            for (k = 0; k < state->telegraphCount; k++) {
                if (state->telegraphs[k].row == r && state->telegraphs[k].col == c) {
                    buf_put_sprite(sx, sy, L"!!!!", L"!!!!",
                                   (WORD)(COL_TILE_TELEGRAPH | BACKGROUND_RED));
                }
            }

            for (k = 0; k < state->minionCount; k++) {
                if (state->minions[k].active &&
                    state->minions[k].row == r && state->minions[k].col == c) {
                    const WORD ma[4] = { COL_TILE_MINION, COL_TILE_BOSS, COL_TILE_BOSS, COL_TILE_MINION };
                    buf_put_sprite_ex(sx, sy, L"\x25C4mm\x25BA", ma, L" \x2580\x2580 ", ma);
                }
            }

            if (state->boss.active && state->boss.row == r && state->boss.col == c) {
                draw_boss_sprite(sx, sy, &state->boss, animFrame);
            }

            for (k = 0; k < MAX_PROJECTILES; k++) {
                if (state->projectiles[k].active &&
                    state->projectiles[k].row == r && state->projectiles[k].col == c) {
                    buf_put_sprite(sx, sy, L" \x2605\x2605 ", L" \x2550\x2550 ",
                                   COL_TILE_PROJ);
                }
            }

            if (state->snoopy.row == r && state->snoopy.col == c) {
                draw_snoopy_sprite(sx, sy, state, animFrame);
            }

            for (k = 0; k < state->ballCount; k++) {
                if (state->balls[k].active &&
                    state->balls[k].row == r && state->balls[k].col == c) {
                    draw_ball_sprite(sx, sy, state->freezeTimerMs > 0, animFrame);
                }
            }
        }
    }

    if (state->paused) {
        buf_put_str(2, 25,
                    ">> *** GAME PAUSED - Press [P] to resume ***",
                    COL_YELLOW);
    } else if (state->toastTimerMs > 0 && state->toastMessage[0] != '\0') {
        snprintf(line, sizeof(line), ">> %s", state->toastMessage);
        buf_put_str(2, 25, line, COL_GREEN);
    }

    buf_put_str(2, 26,
                "[WASD/Arrows] Move [Space] Break [F] Fire [P] Pause [K/F5] Save [M] Mute [Esc] Menu",
                COL_LIGHT_GRAY);

    buf_flush();
}

void console_show_level_intro(const GameState *state)
{
    static const char * const subtitles[CAMPAIGN_LEVEL_COUNT] = {
        "Smash crates with [Space] and rescue Woodstock's flock!",
        "Push blocks carefully and warp through cyan portals!",
        "Slide ice blocks and dodge twin cannonballs!",
        "Time the phasing crystal walls every 3 seconds!",
        "Break [Mystery] crates for [F] Bark Shots! Beat The Red Baron!"
    };
    char stageTag[48];
    char titleLine[64];
    char metaLine[72];
    const char *sub = "Custom deterministic arena - verified solvable!";
    WORD borderCol = COL_YELLOW;
    int elapsed = 0;

    if (!state) {
        return;
    }

    console_flush_input();

    if (state->isSeedLevel) {
        borderCol = COL_GREEN;
        snprintf(stageTag, sizeof(stageTag), "PROCEDURAL SEED STAGE");
        snprintf(titleLine, sizeof(titleLine), "SEED: %s", state->seedString);
        snprintf(metaLine, sizeof(metaLine), "Mode: %s   |   Lives: %d   |   Time: %ds",
                 (state->difficulty == DIFF_HARDCORE) ? "HARDCORE" : "NORMAL",
                 state->lives, LEVEL_TIME_SEC);
    } else {
        int idx = state->levelIndex;
        if (state->boss.active) {
            borderCol = COL_RED;
            snprintf(stageTag, sizeof(stageTag), "FINAL BOSS STAGE (%d / %d)",
                     idx, CAMPAIGN_LEVEL_COUNT);
        } else {
            snprintf(stageTag, sizeof(stageTag), "STAGE %d OF %d",
                     idx, CAMPAIGN_LEVEL_COUNT);
        }
        snprintf(titleLine, sizeof(titleLine), "%s", level_get_title(idx));
        if (idx >= 1 && idx <= CAMPAIGN_LEVEL_COUNT) {
            sub = subtitles[idx - 1];
        }
        snprintf(metaLine, sizeof(metaLine),
                 "Password: %-10s  |  Lives: %d  |  Time: %ds",
                 level_get_password(idx) ? level_get_password(idx) : "N/A",
                 state->lives, LEVEL_TIME_SEC);
    }

    buf_clear();
    buf_draw_box(8, 5, RENDER_WIDTH - 16, 15, borderCol);
    buf_put_str((RENDER_WIDTH - (int)strlen(stageTag)) / 2, 8, stageTag, COL_CYAN);
    buf_put_str((RENDER_WIDTH - (int)strlen(titleLine)) / 2, 10, titleLine, borderCol);
    buf_put_str((RENDER_WIDTH - (int)strlen(sub)) / 2, 12, sub, COL_WHITE);
    buf_put_str((RENDER_WIDTH - (int)strlen(metaLine)) / 2, 15, metaLine, COL_LIGHT_GRAY);
    buf_put_str((RENDER_WIDTH - 10) / 2, 17, "GET READY!", COL_GREEN);
    buf_flush();

    while (elapsed < 1300) {
        if (_kbhit()) {
            int ch = _getch();
            if (ch == 0 || ch == 224) {
                _getch();
            }
            break;
        }
        Sleep(40);
        elapsed += 40;
    }
}

void console_render_visual_guide(void)
{
    GameState preview;
    const char *names[12] = {
        "Snoopy", "Woodstock", "Bouncing Ball", "Breakable Box",
        "Sliding Ice", "Push-Once Box", "Spike Trap", "Stone Wall",
        "Phase Block", "Mystery Crate", "Teleporter", "Red Baron / #"
    };
    const char *descs[12] = {
        "Your hero (gold when Shielded)", "Rescue all 4 birds to win!",
        "Passes through walls; lethal!", "Face & press Space to smash",
        "Slides in push dir; hits Boss!", "Pushes 1 tile once, then locks",
        "Instant death unless Shielded", "Indestructible stone wall",
        "Toggles solid/walkable every 3s", "Freeze, Shield, +Life, Shot/Malus",
        "Warps Snoopy & bouncing Balls", "Boss (4 HP) -> unlocks # cages"
    };
    int i;

    memset(&preview, 0, sizeof(preview));
    preview.blinkVisible = 1;

    buf_clear();
    buf_draw_box(1, 0, RENDER_WIDTH - 2, RENDER_HEIGHT, COL_CYAN);
    buf_put_str(22, 1, "=== VISUAL TILE & ENTITY GUIDE (Page 2/2) ===", COL_YELLOW);

    for (i = 0; i < 12; i++) {
        int colIdx = i / 6;
        int rowIdx = i % 6;
        int baseX = (colIdx == 0) ? 4 : 45;
        int baseY = 4 + rowIdx * 3;

        if (i == 0) {
            draw_snoopy_sprite(baseX, baseY, &preview, 0);
        } else if (i == 2) {
            draw_ball_sprite(baseX, baseY, 0, 0);
        } else if (i == 11) {
            BossState b = { 1, 0, 0, 4, 4, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
            draw_boss_sprite(baseX, baseY, &b, 0);
        } else {
            static const int cellIds[12] = {
                0, CELL_BIRD, 0, CELL_BREAKABLE, CELL_PUSH_AUTO,
                CELL_PUSH_ONCE, CELL_TRAP, CELL_WALL, CELL_BLINK,
                CELL_SURPRISE, CELL_PORTAL_A, 0
            };
            preview.board[0][0] = cellIds[i];
            draw_tile_sprite(&preview, 0, 0, baseX, baseY, 0, 0);
        }

        buf_put_str(baseX + 6, baseY, names[i], COL_WHITE);
        buf_put_str(baseX + 6, baseY + 1, descs[i], COL_LIGHT_GRAY);
    }

    buf_put_str(24, 24, "Press any key to return to the Main Menu...", COL_YELLOW);
    buf_flush();
}

int console_read_arcade_initials(int score, DifficultyMode diff, int victory,
                                 const ScoreEntry *topEntries, int topCount,
                                 char outInitials[4])
{
    char letters[3] = { 'A', 'A', 'A' };
    int slot = 0;
    int i;

    if (!outInitials) {
        return 0;
    }

    while (_kbhit()) {
        _getch();
    }

    while (1) {
        char line[96];
        buf_clear();
        buf_draw_box(2, 0, RENDER_WIDTH - 4, RENDER_HEIGHT,
                     victory ? COL_YELLOW : COL_RED);

        buf_put_str(22, 2,
                    victory ? "*** VICTORY! WOODSTOCK & FLOCK SAVED! ***"
                            : "*** GAME OVER - ARCADE HALL OF FAME ***",
                    victory ? COL_YELLOW : COL_RED);

        snprintf(line, sizeof(line), "FINAL SCORE: %06d     |     MODE: %s",
                 score, (diff == DIFF_HARDCORE) ? "HARDCORE (1.5x)" : "NORMAL");
        buf_put_str(23, 4, line, COL_CYAN);

        buf_put_str(26, 6, "ENTER YOUR 3 INITIALS (A-Z ONLY)", COL_WHITE);

        /* Three giant retro arcade letter wheels */
        for (i = 0; i < 3; i++) {
            int bx = 27 + i * 12;
            int by = 8;
            int active = (i == slot);
            WORD boxCol = active ? COL_YELLOW : COL_DARK_GRAY;
            WORD chCol = active ? (WORD)(COL_YELLOW | BACKGROUND_BLUE) : COL_WHITE;

            buf_put_char(bx + 3, by, active ? 0x25B2 : L' ', COL_YELLOW);
            buf_draw_box(bx, by + 1, 7, 3, boxCol);
            buf_fill_rect(bx + 1, by + 2, 5, 1, L' ', chCol);
            buf_put_char(bx + 3, by + 2, (WCHAR)(unsigned char)letters[i], chCol);
            buf_put_char(bx + 3, by + 4, active ? 0x25BC : L' ', COL_YELLOW);
        }

        buf_put_str(15, 14,
                    "Type [A-Z] or use [Up/Down] & [Left/Right]   |   [Enter] Save   [Esc] Skip",
                    COL_DARK_GRAY);

        /* Top-5 Hall of Fame preview below */
        buf_draw_box(16, 16, 56, 9, COL_DARK_GRAY);
        buf_put_str(34, 17, "ARCADE HALL OF FAME", COL_YELLOW);
        if (topCount <= 0) {
            buf_put_str(30, 20, "BE THE FIRST TO SET A RECORD!", COL_LIGHT_GRAY);
        } else {
            static const char * const ranks[5] = { "1ST", "2ND", "3RD", "4TH", "5TH" };
            int show = (topCount > 5) ? 5 : topCount;
            for (i = 0; i < show; i++) {
                snprintf(line, sizeof(line), "%s   %-3.3s      %06d      %-8s",
                         ranks[i], topEntries[i].playerName, topEntries[i].score,
                         (topEntries[i].difficulty == DIFF_HARDCORE) ? "HARDCORE" : "NORMAL");
                buf_put_str(24, 19 + i, line, (i == 0) ? COL_YELLOW : COL_WHITE);
            }
        }

        buf_flush();

        {
            int ch = _getch();
            if (ch == 0 || ch == 224) {
                int ext = read_extended_code();
                if (ext == 75) {
                    slot = (slot + 2) % 3;
                    audio_play_sfx(SND_MENU_MOVE);
                } else if (ext == 77) {
                    slot = (slot + 1) % 3;
                    audio_play_sfx(SND_MENU_MOVE);
                } else if (ext == 72) {
                    letters[slot] = (letters[slot] == 'Z') ? 'A' : (char)(letters[slot] + 1);
                    audio_play_sfx(SND_MENU_MOVE);
                } else if (ext == 80) {
                    letters[slot] = (letters[slot] == 'A') ? 'Z' : (char)(letters[slot] - 1);
                    audio_play_sfx(SND_MENU_MOVE);
                }
                continue;
            }
            if (ch == KEY_ESC) {
                outInitials[0] = '\0';
                return 0;
            }
            if (ch == '\r' || ch == '\n') {
                outInitials[0] = letters[0];
                outInitials[1] = letters[1];
                outInitials[2] = letters[2];
                outInitials[3] = '\0';
                audio_play_sfx(SND_MENU_SELECT);
                return 1;
            }
            if (ch == 8 || ch == 127) {
                if (letters[slot] != 'A') {
                    letters[slot] = 'A';
                } else if (slot > 0) {
                    slot--;
                    letters[slot] = 'A';
                }
                audio_play_sfx(SND_MENU_MOVE);
                continue;
            }
            if (isalpha((unsigned char)ch)) {
                letters[slot] = (char)toupper((unsigned char)ch);
                if (slot < 2) slot++;
                audio_play_sfx(SND_MENU_MOVE);
            }
        }
    }
}

void console_play_sound(SoundEffect effect, int muted)
{
    if (muted) {
        return;
    }
    audio_play_sfx(effect);
}
