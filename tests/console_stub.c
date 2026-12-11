/**
 * @file console_stub.c
 * @brief Headless test stub for console.h and audio.h enabling automated unit
 *        testing of game, level, and save modules without UI or audio hardware.
 */

#include "console.h"
#include "audio.h"

void console_init(void) {}
void console_shutdown(void) {}
void console_clear(void) {}
void console_set_color(int color) { (void)color; }
void console_set_cursor_visible(int visible) { (void)visible; }
InputAction console_poll_action(void) { return ACT_NONE; }
MenuKey console_read_menu_key(void) { return MKEY_NONE; }
int console_wait_key(void) { return 0; }
void console_flush_input(void) {}

int console_read_field(const char *prompt, char *outBuf, int maxLen,
                       int alnumOnly, int showSlots)
{
    (void)prompt;
    (void)alnumOnly;
    (void)showSlots;
    if (outBuf && maxLen > 0) {
        outBuf[0] = '\0';
    }
    return 0;
}

void console_render_main_menu(int selected, int soundMuted)
{
    (void)selected;
    (void)soundMuted;
}

void console_render_game(const GameState *state) { (void)state; }
void console_show_level_intro(const GameState *state) { (void)state; }
void console_render_visual_guide(void) {}

int console_read_arcade_initials(int score, DifficultyMode diff, int victory,
                                 const ScoreEntry *topEntries, int topCount,
                                 char outInitials[4])
{
    (void)score;
    (void)diff;
    (void)victory;
    (void)topEntries;
    (void)topCount;
    if (outInitials) {
        outInitials[0] = '\0';
    }
    return 0;
}

void console_play_sound(SoundEffect effect, int muted)
{
    (void)effect;
    (void)muted;
}

void audio_init(void) {}
void audio_shutdown(void) {}
void audio_set_music(MusicTrack track) { (void)track; }
void audio_set_paused(int paused) { (void)paused; }
void audio_set_muted(int muted) { (void)muted; }
void audio_play_sfx(SoundEffect effect) { (void)effect; }
