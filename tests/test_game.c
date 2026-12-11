/**
 * @file test_game.c
 * @brief Comprehensive automated test suite for Snoopy's Revenge core mechanics:
 *        campaign level validation, BFS seed determinism, block physics,
 *        ball ricochet & portals, Red Baron Boss AI, scoring, and save/load.
 */

#include <stdio.h>
#include <string.h>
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

static int write_custom_grid_file(const char *path, int extraBall,
                                  int extraToken, int orphanCage)
{
    FILE *fp = fopen(path, "w");
    int r, c;
    if (!fp) {
        return 0;
    }
    for (r = 0; r < BOARD_ROWS; r++) {
        for (c = 0; c < BOARD_COLS; c++) {
            int val = CELL_EMPTY;
            if (r == 0 && c == 0) val = CELL_SNOOPY;
            else if (r == 0 && c >= 1 && c <= BIRDS_PER_LEVEL) val = CELL_BIRD;
            else if (r == 1 && (c == 0 || c == 1)) val = CELL_BALL;
            else if (extraBall && r == 1 && c == 2) val = CELL_BALL;
            else if (orphanCage && r == 2 && c == 0) val = CELL_BOSS_CAGE;
            fprintf(fp, "%d%s", val, (c + 1 < BOARD_COLS) ? " " : "");
        }
        if (extraToken && r == 0) {
            fprintf(fp, " 0");
        }
        fprintf(fp, "\n");
    }
    fclose(fp);
    return 1;
}

static int test_passwords_and_malformed_levels(void)
{
    GameState s;
    char err[128];
    const char *tmpPath = "tests/unit_tmp_level.txt";

    /* Password lookup must be ASCII case-insensitive. */
    TEST_ASSERT(level_find_by_password("doghouse") == 1);
    TEST_ASSERT(level_find_by_password("WoodStock") == 2);
    TEST_ASSERT(level_find_by_password("iCeBlOcK") == 3);
    TEST_ASSERT(level_find_by_password("blinker") == 4);
    TEST_ASSERT(level_find_by_password("rEdBaRoN") == 5);
    TEST_ASSERT(level_find_by_password("unknown") == 0);
    TEST_ASSERT(level_find_by_password("") == 0);
    TEST_ASSERT(level_find_by_password(NULL) == 0);

    /* Metadata bounds */
    TEST_ASSERT(strcmp(level_get_title(0), "Procedural Seed Level") == 0);
    TEST_ASSERT(strcmp(level_get_title(99), "Unknown") == 0);
    TEST_ASSERT(level_get_password(0) == NULL);
    TEST_ASSERT(level_get_password(99) == NULL);

    /* Reject > MAX_BALLS balls */
    init_blank_state(&s);
    TEST_ASSERT(write_custom_grid_file(tmpPath, 1, 0, 0) == 1);
    if (level_load_from_file(&s, tmpPath, err, sizeof(err)) != 0) {
        remove(tmpPath);
        TEST_ASSERT(0);
    }

    /* Reject extra trailing tokens on a grid row */
    init_blank_state(&s);
    TEST_ASSERT(write_custom_grid_file(tmpPath, 0, 1, 0) == 1);
    if (level_load_from_file(&s, tmpPath, err, sizeof(err)) != 0) {
        remove(tmpPath);
        TEST_ASSERT(0);
    }

    /* Reject orphan Boss Cages (14) when no Boss (13) exists */
    init_blank_state(&s);
    TEST_ASSERT(write_custom_grid_file(tmpPath, 0, 0, 1) == 1);
    if (level_load_from_file(&s, tmpPath, err, sizeof(err)) != 0) {
        remove(tmpPath);
        TEST_ASSERT(0);
    }

    remove(tmpPath);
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

    /* Teleporter warps Snoopy while diagonal balls pass over portals unchanged. */
    s.board[2][2] = CELL_PORTAL_A;
    s.board[8][15] = CELL_PORTAL_B;
    game_update_balls(&s);
    TEST_ASSERT(s.balls[0].row == 2 && s.balls[0].col == 2);

    s.snoopy.row = 2;
    s.snoopy.col = 1;
    TEST_ASSERT(game_move_snoopy(&s, DIR_RIGHT) == 1);
    TEST_ASSERT(s.snoopy.row == 8 && s.snoopy.col == 15);
    return 0;
}

static int test_projectile_blocked_by_crates(void)
{
    GameState s;
    int ticks;

    /* Breakable crate blocks Bark Shot before reaching Boss. */
    init_blank_state(&s);
    s.boss.active = 1;
    s.boss.hp = BOSS_MAX_HP;
    s.boss.maxHp = BOSS_MAX_HP;
    s.boss.phase = 1;
    s.boss.row = 2;
    s.boss.col = 9;
    s.board[4][9] = CELL_BREAKABLE;
    s.snoopy.row = 6;
    s.snoopy.col = 9;
    s.facing = DIR_UP;
    s.attackCharges = 2;

    TEST_ASSERT(game_fire_projectile(&s) == 1);
    for (ticks = 0; ticks < 8; ticks++) {
        game_tick(&s, PROJECTILE_STEP_MS);
    }
    TEST_ASSERT(s.boss.hp == BOSS_MAX_HP);
    TEST_ASSERT(s.board[4][9] == CELL_BREAKABLE);

    /* Surprise crate also blocks Bark Shot before reaching Boss. */
    s.board[4][9] = CELL_SURPRISE;
    TEST_ASSERT(game_fire_projectile(&s) == 1);
    for (ticks = 0; ticks < 8; ticks++) {
        game_tick(&s, PROJECTILE_STEP_MS);
    }
    TEST_ASSERT(s.boss.hp == BOSS_MAX_HP);
    TEST_ASSERT(s.board[4][9] == CELL_SURPRISE);
    return 0;
}

static int test_boss_combat_and_cage_unlock(void)
{
    GameState s;
    int i, r, c;
    init_blank_state(&s);
    TEST_ASSERT(level_load_campaign(&s, 5) == 1);

    /* Verify stationary pinned sliding block cannot mash Boss while stunned. */
    {
        GameState stunState;
        init_blank_state(&stunState);
        stunState.birdsRemaining = 1;
        stunState.board[0][0] = CELL_BIRD;
        stunState.board[1][9] = CELL_WALL;
        stunState.boss.active = 1;
        stunState.boss.hp = BOSS_MAX_HP;
        stunState.boss.maxHp = BOSS_MAX_HP;
        stunState.boss.phase = 1;
        stunState.boss.row = 2;
        stunState.boss.col = 9;
        stunState.boss.stunTimerMs = BOSS_STUN_MS;
        stunState.board[3][9] = CELL_PUSH_AUTO;
        stunState.snoopy.row = 4;
        stunState.snoopy.col = 9;
        stunState.facing = DIR_UP;

        TEST_ASSERT(game_move_snoopy(&stunState, DIR_UP) == 0);
        TEST_ASSERT(stunState.boss.hp == BOSS_MAX_HP);
        /* Stunned Boss does not move on tick. */
        game_tick(&stunState, 400);
        TEST_ASSERT(stunState.boss.row == 2 && stunState.boss.col == 9);
    }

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
        if (i == 0) {
            TEST_ASSERT(s.boss.hp == 3);
            TEST_ASSERT(s.boss.stunTimerMs > 0);
        } else if (i == 1) {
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
    /* ALL corner Boss Cages (14) across the entire 10x20 grid must be unlocked. */
    for (r = 0; r < BOARD_ROWS; r++) {
        for (c = 0; c < BOARD_COLS; c++) {
            TEST_ASSERT(s.board[r][c] != CELL_BOSS_CAGE);
        }
    }
    TEST_ASSERT(s.totalScore >= BOSS_DEFEAT_BONUS);
    return 0;
}

static int test_shield_timeout_trap_and_pause(void)
{
    GameState s;

    /* 120s timer expiration must bypass active Invincibility Shield. */
    init_blank_state(&s);
    s.birdsRemaining = 1;
    s.board[0][0] = CELL_BIRD;
    s.lives = 3;
    s.shieldTimerMs = 5000;
    s.remainingMs = 50;
    game_tick(&s, 100);
    TEST_ASSERT(s.remainingMs == 0);
    TEST_ASSERT(s.playerDead == 1);
    TEST_ASSERT(strcmp(s.deathReason, "Time's up! 120 seconds elapsed.") == 0);

    /* Standing on a trap kills Snoopy as soon as Shield expires. */
    init_blank_state(&s);
    s.birdsRemaining = 1;
    s.board[0][0] = CELL_BIRD;
    s.lives = 3;
    s.shieldTimerMs = 150;
    s.board[5][6] = CELL_TRAP;
    TEST_ASSERT(game_move_snoopy(&s, DIR_RIGHT) == 1);
    TEST_ASSERT(s.playerDead == 0);
    TEST_ASSERT(s.snoopy.row == 5 && s.snoopy.col == 6);
    game_tick(&s, 200);
    TEST_ASSERT(s.shieldTimerMs == 0);
    TEST_ASSERT(s.playerDead == 1);
    TEST_ASSERT(strcmp(s.deathReason, "Stepped on a deadly trap!") == 0);

    /* Pause freezes remaining time, balls, and blinking walls. */
    init_blank_state(&s);
    s.remainingMs = 45000;
    s.blinkVisible = 1;
    s.ballCount = 1;
    s.balls[0].row = 4;
    s.balls[0].col = 4;
    s.balls[0].dRow = 1;
    s.balls[0].dCol = 1;
    s.balls[0].active = 1;
    s.paused = 1;
    game_tick(&s, 5000);
    TEST_ASSERT(s.remainingMs == 45000);
    TEST_ASSERT(s.balls[0].row == 4 && s.balls[0].col == 4);
    TEST_ASSERT(s.blinkVisible == 1);
    return 0;
}

static int run_save_roundtrip_checks(const char *tmpSlot, const char *corruptSlot)
{
    GameState s, loaded;
    init_blank_state(&s);
    TEST_ASSERT(level_load_campaign(&s, 2) == 1);

    /* Scoring matches remaining seconds * 100 (and 1.5x in Hardcore) */
    s.remainingMs = 45000;
    s.difficulty = DIFF_NORMAL;
    TEST_ASSERT(game_compute_level_score(&s) == 4500);
    s.difficulty = DIFF_HARDCORE;
    TEST_ASSERT(game_compute_level_score(&s) == 6750);

    /* Save / Load round-trip preserves state accurately and keeps caller mute */
    s.paused = 0;
    s.lives = 2;
    s.totalScore = 3200;
    s.pushUsed[2][2] = 1;
    TEST_ASSERT(save_write_game(&s, tmpSlot) == 1);
    loaded.soundMuted = 0;
    TEST_ASSERT(save_read_game(&loaded, tmpSlot) == 1);
    TEST_ASSERT(loaded.levelIndex == s.levelIndex);
    TEST_ASSERT(loaded.lives == 2);
    TEST_ASSERT(loaded.totalScore == 3200);
    TEST_ASSERT(loaded.remainingMs == 45000);
    TEST_ASSERT(loaded.pushUsed[2][2] == 1);
    TEST_ASSERT(loaded.soundMuted == 0);
    TEST_ASSERT(memcmp(loaded.board, s.board, sizeof(s.board)) == 0);

    /* Reject path traversal & Windows reserved device names */
    TEST_ASSERT(save_write_game(&s, "../escape") == 0);
    TEST_ASSERT(save_read_game(&loaded, "../escape") == 0);
    TEST_ASSERT(save_write_game(&s, "CON") == 0);
    TEST_ASSERT(save_write_game(&s, "NUL") == 0);

    /* Reject corrupt .sav: invalid ball dRow (0) */
    if (s.ballCount > 0) {
        GameState badBall = s;
        badBall.balls[0].dRow = 0;
        TEST_ASSERT(save_write_game(&badBall, corruptSlot) == 1);
        TEST_ASSERT(save_read_game(&loaded, corruptSlot) == 0);
    }

    /* Reject corrupt .sav: birdsRemaining mismatch vs board */
    {
        GameState badBirds = s;
        badBirds.birdsRemaining = 1;
        TEST_ASSERT(save_write_game(&badBirds, corruptSlot) == 1);
        TEST_ASSERT(save_read_game(&loaded, corruptSlot) == 0);
    }

    /* Full mid-Boss-fight save/load preserves transient combat state identically */
    {
        GameState bossSave, bossLoad;
        init_blank_state(&bossSave);
        TEST_ASSERT(level_load_campaign(&bossSave, 5) == 1);
        bossSave.boss.hp = 2;
        bossSave.boss.phase = 2;
        bossSave.boss.row = 3;
        bossSave.boss.col = 11;
        bossSave.boss.stunTimerMs = 600;
        bossSave.boss.flashTimerMs = 200;
        bossSave.boss.moveAccumMs = 175;
        bossSave.boss.dashCooldownMs = 3100;
        bossSave.boss.dashTelegraphMs = 450;
        bossSave.boss.dashDirRow = 1;
        bossSave.boss.dashDirCol = 0;
        bossSave.boss.supplyAccumMs = 5200;
        bossSave.boss.phase2Triggered = 1;
        bossSave.projectiles[0].row = 5;
        bossSave.projectiles[0].col = 9;
        bossSave.projectiles[0].dRow = -1;
        bossSave.projectiles[0].dCol = 0;
        bossSave.projectiles[0].active = 1;
        bossSave.telegraphCount = 1;
        bossSave.telegraphs[0].row = 4;
        bossSave.telegraphs[0].col = 11;
        bossSave.telegraphs[0].timerMs = 450;
        bossSave.telegraphs[0].kind = 0;
        bossSave.ballAccumMs = 80;
        bossSave.blinkAccumMs = 500;
        bossSave.minionAccumMs = 120;
        bossSave.projAccumMs = 35;

        TEST_ASSERT(save_write_game(&bossSave, tmpSlot) == 1);
        TEST_ASSERT(save_read_game(&bossLoad, tmpSlot) == 1);
        TEST_ASSERT(bossLoad.boss.row == 3 && bossLoad.boss.col == 11);
        TEST_ASSERT(bossLoad.boss.moveAccumMs == 175);
        TEST_ASSERT(bossLoad.boss.dashTelegraphMs == 450);
        TEST_ASSERT(bossLoad.boss.dashDirRow == 1 && bossLoad.boss.dashDirCol == 0);
        TEST_ASSERT(bossLoad.projectiles[0].active == 1);
        TEST_ASSERT(bossLoad.projectiles[0].row == 5 && bossLoad.projectiles[0].col == 9);
        TEST_ASSERT(bossLoad.projectiles[0].dRow == -1 && bossLoad.projectiles[0].dCol == 0);
        TEST_ASSERT(bossLoad.telegraphCount == 1);
        TEST_ASSERT(bossLoad.telegraphs[0].row == 4 && bossLoad.telegraphs[0].col == 11);
        TEST_ASSERT(bossLoad.telegraphs[0].timerMs == 450 && bossLoad.telegraphs[0].kind == 0);
        TEST_ASSERT(bossLoad.ballAccumMs == 80 && bossLoad.blinkAccumMs == 500);
        TEST_ASSERT(bossLoad.minionAccumMs == 120 && bossLoad.projAccumMs == 35);

        /* Reject corrupt .sav with invalid telegraph timer */
        bossSave.telegraphs[0].timerMs = 0;
        TEST_ASSERT(save_write_game(&bossSave, corruptSlot) == 1);
        TEST_ASSERT(save_read_game(&bossLoad, corruptSlot) == 0);
    }

    return 0;
}

static int test_pause_scoring_and_save_roundtrip(void)
{
    int rc = run_save_roundtrip_checks("unit_test_tmp", "unit_corrupt_tmp");
    remove("saves/unit_test_tmp.sav");
    remove("saves/unit_corrupt_tmp.sav");
    return rc;
}

static int test_leaderboard_scores_streaming(void)
{
    const char *scoresPath = SCORES_FILE;
    const char *bakPath = "scores_unit_bak.tmp";
    FILE *probe;
    FILE *fp;
    int hadOrig = 0;
    int i, count;
    ScoreEntry entries[MAX_HIGH_SCORES];

    probe = fopen("levels/level1.txt", "r");
    if (probe) {
        fclose(probe);
    } else {
        scoresPath = "../" SCORES_FILE;
        bakPath = "../scores_unit_bak.tmp";
    }

    remove(bakPath);
    if (rename(scoresPath, bakPath) == 0) {
        hadOrig = 1;
    }

    fp = fopen(scoresPath, "w");
    if (!fp) {
        if (hadOrig) (void)rename(bakPath, scoresPath);
        TEST_ASSERT(0);
    }
    fprintf(fp, "MALFORMED_LINE\n");
    fprintf(fp, "BAD_SCORE not_a_num 0\n");
    for (i = 1; i <= 225; i++) {
        fprintf(fp, "PLAYER_%03d %d %d\n", i, i * 100, (i % 2));
    }
    fprintf(fp, "\nANOTHER_BAD\n");
    fclose(fp);

    save_add_score("ACE PILOT", 99999, DIFF_HARDCORE);
    count = save_load_top_scores(entries, MAX_HIGH_SCORES);

    remove(scoresPath);
    if (hadOrig) {
        (void)rename(bakPath, scoresPath);
    }

    TEST_ASSERT(count == MAX_HIGH_SCORES);
    TEST_ASSERT(entries[0].score == 99999);
    TEST_ASSERT(strcmp(entries[0].playerName, "ACE_PILOT") == 0);
    TEST_ASSERT(entries[0].difficulty == DIFF_HARDCORE);
    TEST_ASSERT(entries[1].score == 22500);
    for (i = 1; i < count; i++) {
        TEST_ASSERT(entries[i - 1].score >= entries[i].score);
    }
    return 0;
}

int main(void)
{
    printf("Running Snoopy's Revenge automated tests...\n");
    if (test_campaign_levels_valid_and_solvable() != 0) return 1;
    printf("  [PASS] Campaign levels (1-5) valid & BFS solvable\n");
    if (test_passwords_and_malformed_levels() != 0) return 1;
    printf("  [PASS] Case-insensitive passwords & malformed level rejection\n");
    if (test_seed_generator_determinism_and_bfs() != 0) return 1;
    printf("  [PASS] Seed generator deterministic & 100/100 BFS solvable\n");
    if (test_blocks_and_movement() != 0) return 1;
    printf("  [PASS] Movement, walls, breakable, push-once, sliding, traps\n");
    if (test_blink_and_shield_and_birds() != 0) return 1;
    printf("  [PASS] Blinking blocks, shield protection, bird rescue win\n");
    if (test_balls_and_portals() != 0) return 1;
    printf("  [PASS] Ball wall bounce, obstacle/portal pass-through, Snoopy teleporter\n");
    if (test_projectile_blocked_by_crates() != 0) return 1;
    printf("  [PASS] Bark Shot projectiles blocked by Breakable & Surprise crates\n");
    if (test_boss_combat_and_cage_unlock() != 0) return 1;
    printf("  [PASS] Red Baron stun, anti-mash, 4-HP phases & all-board cage unlock\n");
    if (test_shield_timeout_trap_and_pause() != 0) return 1;
    printf("  [PASS] Timeout bypasses shield, trap after shield expiry, pause freeze\n");
    if (test_pause_scoring_and_save_roundtrip() != 0) return 1;
    printf("  [PASS] Scoring, safe Save/Load round-trip & corrupt save rejection\n");
    if (test_leaderboard_scores_streaming() != 0) return 1;
    printf("  [PASS] Leaderboard streaming (>200 lines & malformed entries)\n");
    printf("ALL TESTS PASSED.\n");
    return 0;
}
