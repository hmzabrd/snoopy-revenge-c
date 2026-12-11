/**
 * @file menu.c
 * @brief Interactive Pixel-Art Main Menu (Arrow keys + Enter), 2-Page Rules
 *        & 4x2 Visual Guide, Difficulty Selector, Retro Arcade Hall of Fame,
 *        Password Jump, Load Game, and Seed Level Generator screens.
 */

#include <stdio.h>
#include <string.h>
#include "menu.h"
#include "console.h"
#include "audio.h"
#include "level.h"
#include "save.h"
#include "game.h"

#define MENU_OPTION_COUNT 7

/**
 * @brief Initializes baseline campaign/seed settings before loading a level.
 * @param state      [OUT] GameState reset to starting campaign defaults.
 * @param diff       [IN]  Selected DifficultyMode.
 * @param soundMuted [IN]  Current mute preference.
 */
static void init_fresh_run(GameState *state, DifficultyMode diff, int soundMuted)
{
    memset(state, 0, sizeof(*state));
    state->lives = INITIAL_LIVES;
    state->difficulty = diff;
    state->totalScore = 0;
    state->soundMuted = soundMuted;
}

/**
 * @brief Prompts the user to pick Normal or Hardcore difficulty using
 *        Arrow keys + Enter (returns 0 on Esc).
 * @param outDiff    [OUT] Selected DifficultyMode.
 * @param soundMuted [IN]  Current mute preference for menu SFX.
 * @return 1 if confirmed, 0 if cancelled with Esc.
 */
static int prompt_difficulty(DifficultyMode *outDiff, int soundMuted)
{
    int selected = 0;

    while (1) {
        MenuKey key;
        console_clear();
        console_set_color(COL_YELLOW);
        printf("\n   +------------------------------------------------------------------+\n");
        printf("   |                        SELECT DIFFICULTY                         |\n");
        printf("   +------------------------------------------------------------------+\n\n");

        console_set_color(selected == 0 ? COL_YELLOW : COL_WHITE);
        printf("     %s  Normal    (Standard ball & boss speed, 1.0x score)\n",
               selected == 0 ? ">>" : "  ");

        console_set_color(selected == 1 ? COL_YELLOW : COL_WHITE);
        printf("     %s  Hardcore  (Faster balls & boss, shorter buffs, 1.5x score)\n\n",
               selected == 1 ? ">>" : "  ");

        console_set_color(COL_DARK_GRAY);
        printf("   [Esc] Back");
        fflush(stdout);

        key = console_read_menu_key();
        if (key == MKEY_UP || key == MKEY_DOWN) {
            selected = 1 - selected;
            console_play_sound(SND_MENU_MOVE, soundMuted);
        } else if (key == MKEY_NUM_1) {
            console_play_sound(SND_MENU_SELECT, soundMuted);
            *outDiff = DIFF_NORMAL;
            return 1;
        } else if (key == MKEY_NUM_2) {
            console_play_sound(SND_MENU_SELECT, soundMuted);
            *outDiff = DIFF_HARDCORE;
            return 1;
        } else if (key == MKEY_SELECT) {
            console_play_sound(SND_MENU_SELECT, soundMuted);
            *outDiff = (selected == 1) ? DIFF_HARDCORE : DIFF_NORMAL;
            return 1;
        } else if (key == MKEY_BACK) {
            return 0;
        }
    }
}

/**
 * @brief Displays 2-page Game Rules (Page 1: Objective & Controls,
 *        Page 2: Full 4x2 Visual Tile & Entity Sprite Guide).
 */
static void show_rules_screen(void)
{
    int key;

    console_clear();
    console_set_color(COL_YELLOW);
    printf("\n   +-----------------------------------------------------------------------+\n");
    printf("   |               SNOOPY'S REVENGE - RULES & CONTROLS (1/2)               |\n");
    printf("   +-----------------------------------------------------------------------+\n\n");

    console_set_color(COL_WHITE);
    printf("   STORY & GOAL:\n");
    console_set_color(COL_LIGHT_GRAY);
    printf("     The Red Baron has scattered Woodstock and his 3 friends across 5\n");
    printf("     guarded zones. Rescue all %d birds per level within %d seconds!\n",
           BIRDS_PER_LEVEL, LEVEL_TIME_SEC);
    printf("     You start with %d lives. Clearing a level awards (time left x %d) pts.\n\n",
           INITIAL_LIVES, SCORE_PER_SECOND);

    console_set_color(COL_CYAN);
    printf("   CONTROLS:\n");
    console_set_color(COL_LIGHT_GRAY);
    printf("     W / A / S / D or Arrows  : Move Snoopy 1 square (no diagonals)\n");
    printf("     Space (or E)             : Smash crate directly in front of Snoopy\n");
    printf("     F                        : Fire Bark Shot when charged (Boss Level)\n");
    printf("     P                        : Pause / Resume (freezes timer & enemies)\n");
    printf("     M                        : Mute / Unmute Music & Sound Effects\n");
    printf("     K or F5                  : Save progress to file & exit to menu\n");
    printf("     Esc                      : Return to Main Menu\n\n");

    console_set_color(COL_YELLOW);
    printf("   Press any key for the Visual Tile Guide (2/2), or [Esc] to go back...");
    key = console_wait_key();
    if (key == KEY_ESC) {
        return;
    }

    console_clear();
    console_render_visual_guide();
    console_wait_key();
}

/**
 * @brief Displays the Retro Arcade Hall of Fame leaderboard.
 */
static void show_scores_screen(void)
{
    static const char * const ranks[10] = {
        " 1ST", " 2ND", " 3RD", " 4TH", " 5TH",
        " 6TH", " 7TH", " 8TH", " 9TH", "10TH"
    };
    ScoreEntry entries[MAX_HIGH_SCORES];
    int count, i;

    console_clear();
    console_set_color(COL_YELLOW);
    printf("\n   +------------------------------------------------------------------+\n");
    printf("   |                     ARCADE HALL OF FAME (TOP %2d)                 |\n",
           MAX_HIGH_SCORES);
    printf("   +------------------------------------------------------------------+\n\n");

    count = save_load_top_scores(entries, MAX_HIGH_SCORES);
    if (count == 0) {
        console_set_color(COL_LIGHT_GRAY);
        printf("   NO RECORDS SET YET. PLAY A GAME AND CLAIM 1ST PLACE!\n");
    } else {
        console_set_color(COL_CYAN);
        printf("   RANK    NAME      SCORE       MODE\n");
        printf("   ----    ------    --------    --------\n");
        for (i = 0; i < count; i++) {
            console_set_color((i == 0) ? COL_YELLOW : (i < 3 ? COL_GREEN : COL_WHITE));
            printf("   %s    %-6.6s    %06d      %s\n",
                   ranks[i], entries[i].playerName, entries[i].score,
                   (entries[i].difficulty == DIFF_HARDCORE) ? "HARDCORE" : "NORMAL");
        }
    }

    console_set_color(COL_LIGHT_GRAY);
    printf("\n   Press any key to return to the Main Menu...");
    console_wait_key();
}

void menu_run(void)
{
    int running = 1;
    int selected = 0;
    int soundMuted = 0;

    audio_set_music(MUSIC_MENU);

    while (running) {
        MenuKey key;
        int chosen = -1;
        GameState state;

        console_render_main_menu(selected, soundMuted);
        key = console_read_menu_key();

        switch (key) {
        case MKEY_UP:
            selected = (selected + MENU_OPTION_COUNT - 1) % MENU_OPTION_COUNT;
            console_play_sound(SND_MENU_MOVE, soundMuted);
            continue;
        case MKEY_DOWN:
            selected = (selected + 1) % MENU_OPTION_COUNT;
            console_play_sound(SND_MENU_MOVE, soundMuted);
            continue;
        case MKEY_MUTE:
            soundMuted = !soundMuted;
            audio_set_muted(soundMuted);
            continue;
        case MKEY_SELECT:
            chosen = selected;
            console_play_sound(SND_MENU_SELECT, soundMuted);
            break;
        case MKEY_BACK:
            chosen = 6;
            break;
        case MKEY_NUM_1: chosen = 0; break;
        case MKEY_NUM_2: chosen = 1; break;
        case MKEY_NUM_3: chosen = 2; break;
        case MKEY_NUM_4: chosen = 3; break;
        case MKEY_NUM_5: chosen = 4; break;
        case MKEY_NUM_6: chosen = 5; break;
        case MKEY_NUM_7: chosen = 6; break;
        default:
            continue;
        }

        selected = chosen;
        switch (chosen) {
        case 0: { /* Start New Game */
            DifficultyMode diff;
            if (!prompt_difficulty(&diff, soundMuted)) {
                break;
            }
            init_fresh_run(&state, diff, soundMuted);
            if (level_load_campaign(&state, 1)) {
                game_run_session(&state);
                soundMuted = state.soundMuted;
                audio_set_music(MUSIC_MENU);
            } else {
                console_clear();
                console_set_color(COL_RED);
                printf("\n   Error: Could not load levels/level1.txt!\n");
                console_wait_key();
            }
            break;
        }

        case 1: { /* Load Saved Game */
            char saveName[32];
            console_clear();
            console_set_color(COL_CYAN);
            printf("\n   +------------------------------------------------------------------+\n");
            printf("   |                         LOAD SAVED GAME                          |\n");
            printf("   +------------------------------------------------------------------+\n\n");
            console_set_color(COL_DARK_GRAY);
            printf("   Press [Esc] to return to Main Menu.\n\n");
            if (!console_read_field("   Save slot name: ", saveName, 20, 1, 0)) {
                break;
            }
            if (save_read_game(&state, saveName)) {
                state.soundMuted = soundMuted;
                game_run_session(&state);
                soundMuted = state.soundMuted;
                audio_set_music(MUSIC_MENU);
            } else {
                console_set_color(COL_RED);
                printf("\n   Save file not found or invalid.\n");
                console_set_color(COL_LIGHT_GRAY);
                printf("   Press any key to return...");
                console_wait_key();
            }
            break;
        }

        case 2: /* Game Rules & Visual Guide */
            show_rules_screen();
            break;

        case 3: { /* Jump to Level via Password */
            char pw[MAX_PASSWORD_LEN + 1];
            int lvl;
            console_clear();
            console_set_color(COL_CYAN);
            printf("\n   +------------------------------------------------------------------+\n");
            printf("   |                      JUMP TO LEVEL PASSWORD                      |\n");
            printf("   +------------------------------------------------------------------+\n\n");
            console_set_color(COL_DARK_GRAY);
            printf("   Press [Esc] to return to Main Menu.\n\n");
            if (!console_read_field("   Password: ", pw, MAX_PASSWORD_LEN, 1, 0)) {
                break;
            }
            lvl = level_find_by_password(pw);
            if (lvl > 0) {
                DifficultyMode diff;
                if (!prompt_difficulty(&diff, soundMuted)) {
                    break;
                }
                init_fresh_run(&state, diff, soundMuted);
                if (level_load_campaign(&state, lvl)) {
                    game_run_session(&state);
                    soundMuted = state.soundMuted;
                    audio_set_music(MUSIC_MENU);
                } else {
                    console_set_color(COL_RED);
                    printf("\n   Error loading level %d.\n", lvl);
                    console_wait_key();
                }
            } else {
                console_set_color(COL_RED);
                printf("\n   Unknown password.\n");
                console_set_color(COL_LIGHT_GRAY);
                printf("   Press any key to return...");
                console_wait_key();
            }
            break;
        }

        case 4: /* High Scores */
            show_scores_screen();
            break;

        case 5: { /* Seed Level Generator (right above Quit) */
            char seed[SEED_INPUT_MAX + 1];
            DifficultyMode diff;
            if (!prompt_difficulty(&diff, soundMuted)) {
                break;
            }
            console_clear();
            console_set_color(COL_GREEN);
            printf("\n   +------------------------------------------------------------------+\n");
            printf("   |                       SEED LEVEL GENERATOR                       |\n");
            printf("   +------------------------------------------------------------------+\n\n");
            console_set_color(COL_WHITE);
            printf("   Enter up to %d characters (A-Z, 0-9) for a deterministic custom level.\n",
                   SEED_INPUT_MAX);
            printf("   Leave blank + Enter for a random seed, or press [Esc] to go back.\n\n");
            if (!console_read_field("   Seed: ", seed, SEED_INPUT_MAX, 1, 1)) {
                break;
            }
            init_fresh_run(&state, diff, soundMuted);
            level_generate_from_seed(&state, seed);
            game_run_session(&state);
            soundMuted = state.soundMuted;
            audio_set_music(MUSIC_MENU);
            break;
        }

        case 6: /* Quit */
            running = 0;
            break;

        default:
            break;
        }
    }

    audio_set_music(MUSIC_NONE);
    console_clear();
    console_set_cursor_visible(1);
    console_set_color(COL_LIGHT_GRAY);
}
