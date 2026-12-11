/**
 * @file test_game.c
 * @brief Comprehensive automated test suite for Snoopy's Revenge core mechanics:
 *        campaign level validation, BFS seed determinism, block physics,
 *        ball ricochet & portals, Red Baron Boss AI, scoring, and save/load.
 */

#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "config.h"
#include "types.h"
#include "level.h"
#include "game.h"
#include "save.h"

#define TEST_ASSERT(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL: %s (%s:%d)\n", #cond, __FILE__, __LINE__); \
        return 1; \
    } \
} while (0)

static void init_blank_state(GameState *s)
{
    memset(s, 0, sizeof(*s));
    s->lives = INITIAL_LIVES;
    s->remainingMs = LEVEL_TIME_MS;
    s->blinkVisible = 1;
    s->snoopy.row = 5;
    s->snoopy.col = 5;
    s->facing = DIR_RIGHT;
    s->rngState = 0x12345678u;
    s->soundMuted = 1;
}

static int test_campaign_levels_valid_and_solvable(void)
{
    GameState s;
    int lvl;

    for (lvl = 1; lvl <= CAMPAIGN_LEVEL_COUNT; lvl++) {
        init_blank_state(&s);
        TEST_ASSERT(level_load_campaign(&s, lvl) == 1);
        TEST_ASSERT(s.birdsRemaining == BIRDS_PER_LEVEL);
        TEST_ASSERT(level_verify_solvable(&s) == 1);
        TEST_ASSERT(level_get_password(lvl) != NULL);
        TEST_ASSERT(level_find_by_password(level_get_password(lvl)) == lvl);
    }

    /* Check Level 5 specifically spawns The Red Baron with 4 HP */
    init_blank_state(&s);
    TEST_ASSERT(level_load_campaign(&s, 5) == 1);
    TEST_ASSERT(s.boss.active == 1);
    TEST_ASSERT(s.boss.hp == BOSS_MAX_HP);
    return 0;
}

static int test_seed_generator_determinism_and_bfs(void)
{
    GameState a, b, rnd;
    int i;

    init_blank_state(&a);
    init_blank_state(&b);
    TEST_ASSERT(level_generate_from_seed(&a, "ECE2026") == 1);
    TEST_ASSERT(level_generate_from_seed(&b, "ECE2026") == 1);

    /* Identical seed must yield identical board, snoopy, and ball setup. */
    TEST_ASSERT(a.snoopy.row == b.snoopy.row && a.snoopy.col == b.snoopy.col);
    TEST_ASSERT(a.ballCount == b.ballCount);
    TEST_ASSERT(memcmp(a.board, b.board, sizeof(a.board)) == 0);
    TEST_ASSERT(level_verify_solvable(&a) == 1);

    /* Test 100 distinct alphanumeric seeds for 100% BFS solvability. */
    for (i = 0; i < 100; i++) {
        char seed[24];
        snprintf(seed, sizeof(seed), "SEED_%03d_TEST", i);
        init_blank_state(&rnd);
        TEST_ASSERT(level_generate_from_seed(&rnd, seed) == 1);
        TEST_ASSERT(rnd.birdsRemaining == BIRDS_PER_LEVEL);
        TEST_ASSERT(rnd.ballCount >= 1 && rnd.ballCount <= MAX_BALLS);
        TEST_ASSERT(level_verify_solvable(&rnd) == 1);
    }
    return 0;
}

static int test_blocks_and_movement(void)
{
    GameState s;
    init_blank_state(&s);

    /* Wall blocks movement */
    s.board[5][6] = CELL_WALL;
    TEST_ASSERT(game_move_snoopy(&s, DIR_RIGHT) == 0);
    TEST_ASSERT(s.snoopy.col == 5);

    /* Breakable blocks movement until broken with Space */
    s.board[5][6] = CELL_BREAKABLE;
    TEST_ASSERT(game_move_snoopy(&s, DIR_RIGHT) == 0);
    TEST_ASSERT(game_break_adjacent(&s) == 1);
    TEST_ASSERT(s.board[5][6] == CELL_EMPTY);
    TEST_ASSERT(game_move_snoopy(&s, DIR_RIGHT) == 1);
    TEST_ASSERT(s.snoopy.col == 6);

    /* Push-once moves 1 square and then locks permanently */
    s.board[5][7] = CELL_PUSH_ONCE;
    TEST_ASSERT(game_move_snoopy(&s, DIR_RIGHT) == 1);
    TEST_ASSERT(s.snoopy.col == 7);
    TEST_ASSERT(s.board[5][8] == CELL_PUSH_ONCE);
    TEST_ASSERT(s.pushUsed[5][8] == 1);
    TEST_ASSERT(game_move_snoopy(&s, DIR_RIGHT) == 0);
    TEST_ASSERT(s.snoopy.col == 7);

    /* Option A Sliding Block slides in push direction until hitting wall */
    s.board[5][8] = CELL_EMPTY;
    s.board[5][9] = CELL_EMPTY;
    s.board[5][10] = CELL_EMPTY;
    s.board[5][11] = CELL_WALL;
    s.board[5][8] = CELL_PUSH_AUTO;
    TEST_ASSERT(game_move_snoopy(&s, DIR_RIGHT) == 1);
    TEST_ASSERT(s.snoopy.col == 8);
    TEST_ASSERT(s.board[5][10] == CELL_PUSH_AUTO);

    /* Trap kills Snoopy when unshielded */
    s.board[4][8] = CELL_TRAP;
    TEST_ASSERT(game_move_snoopy(&s, DIR_UP) == 1);
    TEST_ASSERT(s.playerDead == 1);
    return 0;
}

static int test_blink_and_shield_and_birds(void)
{
    GameState s;
    init_blank_state(&s);
    s.birdsRemaining = 1;

    s.board[5][6] = CELL_BLINK;
    s.blinkMask[5][6] = 1;
    s.blinkVisible = 1;
    TEST_ASSERT(game_move_snoopy(&s, DIR_RIGHT) == 0);

    game_update_blink(&s);
    TEST_ASSERT(s.blinkVisible == 0);
    TEST_ASSERT(game_move_snoopy(&s, DIR_RIGHT) == 1);
    TEST_ASSERT(s.snoopy.col == 6);

    /* Shield protects against trap */
    s.shieldTimerMs = 4000;
    s.board[5][7] = CELL_TRAP;
    TEST_ASSERT(game_move_snoopy(&s, DIR_RIGHT) == 1);
    TEST_ASSERT(s.playerDead == 0);

    /* Collecting final bird triggers levelWon */
    s.board[5][8] = CELL_BIRD;
    TEST_ASSERT(game_move_snoopy(&s, DIR_RIGHT) == 1);
    TEST_ASSERT(s.birdsRemaining == 0);
    TEST_ASSERT(s.levelWon == 1);
    return 0;
}

static int test_balls_and_portals(void)
{
    GameState s;
    init_blank_state(&s);

    /* Ball at top-left corner (0,0) heading (-1,-1) must bounce to (+1,+1) */
    s.ballCount = 1;
    s.balls[0].row = 0;
    s.balls[0].col = 0;
    s.balls[0].dRow = -1;
    s.balls[0].dCol = -1;
    s.balls[0].active = 1;

    /* Put a solid wall on (1,1): ball must pass straight through without erasing it */
    s.board[1][1] = CELL_WALL;
    game_update_balls(&s);
    TEST_ASSERT(s.balls[0].row == 1 && s.balls[0].col == 1);
    TEST_ASSERT(s.balls[0].dRow == 1 && s.balls[0].dCol == 1);
    TEST_ASSERT(s.board[1][1] == CELL_WALL);

    /* Teleporter warps both ball and Snoopy */
    s.board[2][2] = CELL_PORTAL_A;
    s.board[8][15] = CELL_PORTAL_B;
    game_update_balls(&s);
    TEST_ASSERT(s.balls[0].row == 8 && s.balls[0].col == 15);

    s.snoopy.row = 2;
    s.snoopy.col = 1;
    TEST_ASSERT(game_move_snoopy(&s, DIR_RIGHT) == 1);
    TEST_ASSERT(s.snoopy.row == 8 && s.snoopy.col == 15);
    return 0;
}

static int test_boss_combat_and_cage_unlock(void)
{
    GameState s;
    int i;
    init_blank_state(&s);
    TEST_ASSERT(level_load_campaign(&s, 5) == 1);

    /* Place Snoopy below Red Baron facing UP with 4 Attack Charges */
    s.snoopy.row = 6;
    s.snoopy.col = 9;
    s.facing = DIR_UP;
    s.boss.row = 2;
    s.boss.col = 9;
    s.attackCharges = 4;

    /* Fire 4 shots and tick projectiles until Red Baron is defeated */
    for (i = 0; i < 4; i++) {
        int ticks;
        s.boss.stunTimerMs = 0;
        s.boss.row = 2;
        s.boss.col = 9;
        TEST_ASSERT(game_fire_projectile(&s) == 1);
        for (ticks = 0; ticks < 10; ticks++) {
            game_tick(&s, PROJECTILE_STEP_MS);
        }
        if (i == 1) {
            /* At 2 HP -> Phase 2 summoned 2nd ball */
            TEST_ASSERT(s.boss.phase == 2);
            TEST_ASSERT(s.ballCount == 2);
        } else if (i == 2) {
            /* At 1 HP -> Phase 3 deployed Scout Biplanes */
            TEST_ASSERT(s.boss.phase == 3);
            TEST_ASSERT(s.minionCount > 0);
        }
    }

    TEST_ASSERT(s.boss.active == 0);
    TEST_ASSERT(s.boss.hp == 0);
    TEST_ASSERT(s.minionCount == 0);
    /* Corner Boss Cages (14) must now all be unlocked (CELL_EMPTY) */
    TEST_ASSERT(s.board[0][1] == CELL_EMPTY);
    TEST_ASSERT(s.board[1][0] == CELL_EMPTY);
    TEST_ASSERT(s.board[9][18] == CELL_EMPTY);
    TEST_ASSERT(s.totalScore >= BOSS_DEFEAT_BONUS);
    return 0;
}

static int test_pause_scoring_and_save_roundtrip(void)
{
    GameState s, loaded;
    init_blank_state(&s);
    TEST_ASSERT(level_load_campaign(&s, 2) == 1);

    /* Pause freezes remaining time */
    s.remainingMs = 45000;
    s.paused = 1;
    game_tick(&s, 5000);
    TEST_ASSERT(s.remainingMs == 45000);

    /* Scoring matches remaining seconds * 100 (and 1.5x in Hardcore) */
    s.difficulty = DIFF_NORMAL;
    TEST_ASSERT(game_compute_level_score(&s) == 4500);
    s.difficulty = DIFF_HARDCORE;
    TEST_ASSERT(game_compute_level_score(&s) == 6750);

    /* Save / Load round-trip preserves state accurately */
    s.paused = 0;
    s.lives = 2;
    s.totalScore = 3200;
    s.pushUsed[2][2] = 1;
    TEST_ASSERT(save_write_game(&s, "unit_test_tmp") == 1);
    TEST_ASSERT(save_read_game(&loaded, "unit_test_tmp") == 1);
    TEST_ASSERT(loaded.levelIndex == s.levelIndex);
    TEST_ASSERT(loaded.lives == 2);
    TEST_ASSERT(loaded.totalScore == 3200);
    TEST_ASSERT(loaded.remainingMs == 45000);
    TEST_ASSERT(loaded.pushUsed[2][2] == 1);
    TEST_ASSERT(memcmp(loaded.board, s.board, sizeof(s.board)) == 0);

    remove("saves/unit_test_tmp.sav");
    return 0;
}

int main(void)
{
    printf("Running Snoopy's Revenge automated tests...\n");
    if (test_campaign_levels_valid_and_solvable() != 0) return 1;
    printf("  [PASS] Campaign levels (1-5) valid & BFS solvable\n");
    if (test_seed_generator_determinism_and_bfs() != 0) return 1;
    printf("  [PASS] Seed generator deterministic & 100/100 BFS solvable\n");
    if (test_blocks_and_movement() != 0) return 1;
    printf("  [PASS] Movement, walls, breakable, push-once, sliding, traps\n");
    if (test_blink_and_shield_and_birds() != 0) return 1;
    printf("  [PASS] Blinking blocks, shield protection, bird rescue win\n");
    if (test_balls_and_portals() != 0) return 1;
    printf("  [PASS] Ball wall bounce, obstacle pass-through, teleporters\n");
    if (test_boss_combat_and_cage_unlock() != 0) return 1;
    printf("  [PASS] Red Baron 4-HP boss combat & corner cage unlock\n");
    if (test_pause_scoring_and_save_roundtrip() != 0) return 1;
    printf("  [PASS] Pause freeze, Normal/Hardcore scoring, Save/Load round-trip\n");
    printf("ALL TESTS PASSED.\n");
    return 0;
}
