/**
 * @file console.h
 * @brief Windows console initialization, double-buffered zero-flicker 4x2 sprite
 *        rendering, pixel-art Main Menu, retro 3-letter arcade score entry,
 *        and interactive input widgets.
 */

#ifndef CONSOLE_H
#define CONSOLE_H

#include "types.h"
#include "audio.h"

/**
 * @enum MenuKey
 * @brief Normalized navigation and selection keys for interactive menus.
 */
typedef enum {
    MKEY_NONE = 0,
    MKEY_UP,
    MKEY_DOWN,
    MKEY_SELECT,
    MKEY_BACK,
    MKEY_MUTE,
    MKEY_NUM_1,
    MKEY_NUM_2,
    MKEY_NUM_3,
    MKEY_NUM_4,
    MKEY_NUM_5,
    MKEY_NUM_6,
    MKEY_NUM_7
} MenuKey;

/**
 * @brief Initializes the Windows console, font scaling, window sizing, and audio.
 */
void console_init(void);

/**
 * @brief Releases console audio resources before exiting the application.
 */
void console_shutdown(void);

/**
 * @brief Clears the console screen and resets the text cursor to (0, 0).
 */
void console_clear(void);

/**
 * @brief Sets the active console foreground text color.
 * @param color [IN] Windows console foreground color attribute (0..15).
 */
void console_set_color(int color);

/**
 * @brief Shows or hides the blinking console text cursor.
 * @param visible [IN] Non-zero to show cursor, 0 to hide it.
 */
void console_set_cursor_visible(int visible);

/**
 * @brief Polls keyboard input without blocking for Enter.
 * @return Normalized InputAction (or ACT_NONE if no key was pressed).
 */
InputAction console_poll_action(void);

/**
 * @brief Blocks until the user presses a menu navigation or shortcut key.
 * @return Normalized MenuKey value.
 */
MenuKey console_read_menu_key(void);

/**
 * @brief Drains queued keys and waits for any single key press.
 * @return Lower-case ASCII character pressed, or 0 for extended keys.
 */
int console_wait_key(void);

/**
 * @brief Discards any pending unread keypresses from the console input buffer.
 */
void console_flush_input(void);

/**
 * @brief Reads text interactively with a strict max character cap and instant
 *        Esc cancellation back to the previous screen.
 * @param prompt    [IN]  Prompt text printed before the input slot.
 * @param outBuf    [OUT] Destination buffer receiving entered string.
 * @param maxLen    [IN]  Hard character limit.
 * @param alnumOnly [IN]  If non-zero, restricts input to [A-Za-z0-9_-].
 * @param showSlots [IN]  If non-zero, renders '_' slots and (len/maxLen).
 * @return 1 if confirmed with Enter, 0 if cancelled with Esc.
 */
int console_read_field(const char *prompt, char *outBuf, int maxLen,
                       int alnumOnly, int showSlots);

/**
 * @brief Renders the pixel-art Main Menu (Snoopy & Red Doghouse + Woodstock)
 *        with zero flicker inside the 88x27 double buffer.
 * @param selected   [IN] Zero-based selected menu option [0..6].
 * @param soundMuted [IN] Non-zero if audio is muted.
 */
void console_render_main_menu(int selected, int soundMuted);

/**
 * @brief Renders the entire game frame (HUD, 60-segment timer, multi-color
 *        animated 4x2 sprites, entities, telegraphs, and controls) flicker-free.
 * @param state [IN] Read-only pointer to the current GameState.
 */
void console_render_game(const GameState *state);

/**
 * @brief Displays a brief centered arcade Level Title Card before a stage begins
 *        (auto-advances after ~1.3s or immediately when any key is pressed).
 * @param state [IN] Initialized GameState for the upcoming stage.
 */
void console_show_level_intro(const GameState *state);

/**
 * @brief Renders the full-screen 4x2 Visual Tile & Entity Guide page using the
 *        exact in-game multi-color sprites.
 */
void console_render_visual_guide(void);

/**
 * @brief Displays a retro 3-letter arcade cabinet high-score entry screen
 *        supporting both direct A-Z typing and Left/Right/Up/Down wheel cycling.
 * @param score       [IN]  Final score achieved.
 * @param diff        [IN]  DifficultyMode played.
 * @param victory     [IN]  Non-zero on victory, 0 on Game Over.
 * @param topEntries  [IN]  Existing top leaderboard entries to preview.
 * @param topCount    [IN]  Number of entries in topEntries.
 * @param outInitials [OUT] Output 3 uppercase initials + NUL (size >= 4).
 * @return 1 if player confirmed initials with Enter, 0 if skipped with Esc.
 */
int console_read_arcade_initials(int score, DifficultyMode diff, int victory,
                                 const ScoreEntry *topEntries, int topCount,
                                 char outInitials[4]);

/**
 * @brief Triggers a chiptune sound effect if audio is not muted.
 * @param effect [IN] SoundEffect identifier to play.
 * @param muted  [IN] Non-zero to suppress playback.
 */
void console_play_sound(SoundEffect effect, int muted);

#endif /* CONSOLE_H */
