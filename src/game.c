/**
 * @file game.c
 * @brief Implementation of core puzzle mechanics, Surprise power-ups,
 *        diagonal ball physics, teleporters, and The Red Baron boss AI.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "game.h"
#include "level.h"
#include "save.h"
#include "console.h"

/**
 * @brief Converts a Direction enum into signed row/column deltas.
 * @param dir [IN]  Cardinal direction.
 * @param dr  [OUT] Row step (-1, 0, or +1).
 * @param dc  [OUT] Column step (-1, 0, or +1).
 */
static void dir_to_delta(Direction dir, int *dr, int *dc)
{
    *dr = 0;
    *dc = 0;
    switch (dir) {
    case DIR_UP:    *dr = -1; break;
    case DIR_RIGHT: *dc =  1; break;
    case DIR_DOWN:  *dr =  1; break;
    case DIR_LEFT:  *dc = -1; break;
    }
}

/**
 * @brief Checks if (r, c) lies inside the 10x20 grid.
 * @param r [IN] Row index.
 * @param c [IN] Column index.
 * @return 1 if in bounds, 0 otherwise.
 */
static int in_bounds(int r, int c)
{
    return r >= 0 && r < BOARD_ROWS && c >= 0 && c < BOARD_COLS;
}

/**
 * @brief Sets a temporary toast banner below the game board.
 * @param state [IN/OUT] Active GameState.
 * @param msg   [IN]     Message string to show.
 */
static void set_toast(GameState *state, const char *msg)
{
    snprintf(state->toastMessage, sizeof(state->toastMessage), "%s", msg);
    state->toastTimerMs = TOAST_DURATION_MS;
}

/* Replaced find_tile with shared level_find_tile() from level.h. */

/**
 * @brief Checks if any active entity (Boss or Minion) occupies cell (r, c).
 * @param state [IN] Current GameState.
 * @param r     [IN] Row coordinate.
 * @param c     [IN] Column coordinate.
 * @return 1 if occupied by Boss or an active Minion, 0 otherwise.
 */
static int is_occupied_by_enemy(const GameState *state, int r, int c)
{
    int i;
    if (state->boss.active && state->boss.row == r && state->boss.col == c) {
        return 1;
    }
    for (i = 0; i < state->minionCount; i++) {
        if (state->minions[i].active &&
            state->minions[i].row == r && state->minions[i].col == c) {
            return 1;
        }
    }
    return 0;
}

/**
 * @brief Marks Snoopy dead unless the Invincibility Shield protects against the hit.
 * @param state        [IN/OUT] Active GameState.
 * @param reason       [IN]     Descriptive cause of death shown on screen.
 * @param ignoreShield [IN]     Non-zero for lethal conditions like timeout expiry.
 */
static void trigger_player_hit(GameState *state, const char *reason, int ignoreShield)
{
    if (state->playerDead || state->levelWon) {
        return;
    }
    if (!ignoreShield && state->shieldTimerMs > 0) {
        return;
    }
    state->playerDead = 1;
    snprintf(state->deathReason, sizeof(state->deathReason), "%s", reason);
    console_play_sound(SND_HURT, state->soundMuted);
}

/**
 * @brief Checks lethal collisions between Snoopy and traps, balls, Boss, or minions.
 * @param state [IN/OUT] Active GameState to test.
 */
static void check_entity_collisions(GameState *state)
{
    int i;
    if (state->playerDead || state->levelWon) {
        return;
    }

    if (in_bounds(state->snoopy.row, state->snoopy.col) &&
        state->board[state->snoopy.row][state->snoopy.col] == CELL_TRAP) {
        trigger_player_hit(state, "Stepped on a deadly trap!", 0);
        return;
    }

    for (i = 0; i < state->ballCount; i++) {
        if (state->balls[i].active &&
            state->balls[i].row == state->snoopy.row &&
            state->balls[i].col == state->snoopy.col) {
            trigger_player_hit(state, "Hit by a bouncing ball!", 0);
            return;
        }
    }

    if (state->boss.active &&
        state->boss.row == state->snoopy.row &&
        state->boss.col == state->snoopy.col) {
        trigger_player_hit(state, "Caught by The Red Baron!", 0);
        return;
    }

    for (i = 0; i < state->minionCount; i++) {
        if (state->minions[i].active &&
            state->minions[i].row == state->snoopy.row &&
            state->minions[i].col == state->snoopy.col) {
            trigger_player_hit(state, "Intercepted by a Scout Biplane!", 0);
            return;
        }
    }
}

/**
 * @brief Adds a visual telegraph warning marker if within bounds and capacity.
 * @param state   [IN/OUT] Active GameState.
 * @param r       [IN]     Target row.
 * @param c       [IN]     Target col.
 * @param timerMs [IN]     Warning duration in ms.
 * @param kind    [IN]     0 = Dash line, 1 = Trap/Blink drop.
 */
static void add_telegraph(GameState *state, int r, int c, int timerMs, int kind)
{
    if (!in_bounds(r, c) || state->telegraphCount >= MAX_TELEGRAPHS) {
        return;
    }
    state->telegraphs[state->telegraphCount].row = r;
    state->telegraphs[state->telegraphCount].col = c;
    state->telegraphs[state->telegraphCount].timerMs = timerMs;
    state->telegraphs[state->telegraphCount].kind = kind;
    state->telegraphCount++;
}

/**
 * @brief Finds an empty board tile at least minDist Manhattan steps from Snoopy
 *        and not occupied by entities or birds.
 * @param state   [IN/OUT] GameState providing RNG and grid.
 * @param minDist [IN]     Minimum Manhattan distance from Snoopy.
 * @param outR    [OUT]    Selected row.
 * @param outC    [OUT]    Selected column.
 * @return 1 if an empty tile was found, 0 otherwise.
 */
static int pick_safe_empty_cell(GameState *state, int minDist, int *outR, int *outC)
{
    int attempt;
    for (attempt = 0; attempt < 80; attempt++) {
        int r = (int)(level_next_rng(state) % BOARD_ROWS);
        int c = (int)(level_next_rng(state) % BOARD_COLS);
        int dist = abs(r - state->snoopy.row) + abs(c - state->snoopy.col);

        if (state->board[r][c] == CELL_EMPTY && dist >= minDist &&
            !is_occupied_by_enemy(state, r, c)) {
            *outR = r;
            *outC = c;
            return 1;
        }
    }
    return 0;
}

/**
 * @brief Unlocks all corner Boss Cages and clears minions/telegraphs on Boss defeat.
 * @param state [IN/OUT] Active GameState.
 */
static void defeat_boss(GameState *state)
{
    int r, c;
    int bonus = BOSS_DEFEAT_BONUS;
    if (state->difficulty == DIFF_HARDCORE) {
        bonus = (bonus * HARDCORE_SCORE_NUM) / HARDCORE_SCORE_DEN;
    }

    state->boss.active = 0;
    state->totalScore += bonus;
    state->minionCount = 0;
    state->telegraphCount = 0;
    memset(state->minions, 0, sizeof(state->minions));
    memset(state->projectiles, 0, sizeof(state->projectiles));

    for (r = 0; r < BOARD_ROWS; r++) {
        for (c = 0; c < BOARD_COLS; c++) {
            if (state->board[r][c] == CELL_BOSS_CAGE) {
                state->board[r][c] = CELL_EMPTY;
            }
        }
    }

    console_play_sound(SND_VICTORY, state->soundMuted);
    set_toast(state, "RED BARON DEFEATED! Corner cages opened - rescue all 4 birds!");
}

/**
 * @brief Triggers Phase 2 reinforcements (2nd ball + telegraphed trap drops).
 * @param state [IN/OUT] Active GameState.
 */
static void spawn_boss_phase2(GameState *state)
{
    int tr, tc, n;
    state->boss.phase = 2;
    state->boss.phase2Triggered = 1;

    if (state->ballCount < MAX_BALLS) {
        int br = 1, bc = 17;
        if (abs(br - state->snoopy.row) + abs(bc - state->snoopy.col) < 4) {
            br = 8;
            bc = 2;
        }
        state->balls[state->ballCount].row = br;
        state->balls[state->ballCount].col = bc;
        state->balls[state->ballCount].dRow = 1;
        state->balls[state->ballCount].dCol = -1;
        state->balls[state->ballCount].active = 1;
        state->ballCount++;
    }

    for (n = 0; n < 2; n++) {
        if (pick_safe_empty_cell(state, 3, &tr, &tc)) {
            add_telegraph(state, tr, tc, BOSS_TELEGRAPH_MS + 400, 1);
        }
    }
    set_toast(state, "PHASE 2! Red Baron summoned a 2nd Ball & incoming Traps!");
}

/**
 * @brief Triggers Phase 3 reinforcements (Scout Biplanes + Mystery crate refills).
 * @param state [IN/OUT] Active GameState.
 */
static void spawn_boss_phase3(GameState *state)
{
    int mr, mc, sr, sc, n;
    state->boss.phase = 3;
    state->boss.phase3Triggered = 1;

    for (n = 0; n < 2 && state->minionCount < MAX_MINIONS; n++) {
        if (pick_safe_empty_cell(state, 4, &mr, &mc)) {
            Minion *m = &state->minions[state->minionCount++];
            m->row = mr;
            m->col = mc;
            m->dRow = (n == 0) ? 0 : 1;
            m->dCol = (n == 0) ? 1 : 0;
            m->active = 1;
        }
    }

    for (n = 0; n < 2; n++) {
        if (pick_safe_empty_cell(state, 2, &sr, &sc)) {
            state->board[sr][sc] = CELL_SURPRISE;
        }
    }
    set_toast(state, "FINAL PHASE! Red Baron deployed Scout Biplanes!");
}

/**
 * @brief Applies damage to The Red Baron, handles knockback/stun, phase
 *        reinforcements, and unlocking corner cages at 0 HP.
 * @param state  [IN/OUT] Active GameState.
 * @param amount [IN]     Damage points to subtract.
 * @param pushDr [IN]     Knockback row direction.
 * @param pushDc [IN]     Knockback col direction.
 * @param hitMsg [IN]     Toast prefix describing the hit.
 */
static void damage_boss(GameState *state, int amount, int pushDr, int pushDc,
                        const char *hitMsg)
{
    int kr, kc;
    int phaseChanged = 0;
    if (!state->boss.active) {
        return;
    }

    state->boss.hp -= amount;
    if (state->boss.hp < 0) {
        state->boss.hp = 0;
    }
    state->boss.flashTimerMs = BOSS_FLASH_MS;
    state->boss.stunTimerMs = BOSS_STUN_MS;
    if (state->boss.dashTelegraphMs > 0) {
        int ti;
        state->boss.dashTelegraphMs = 0;
        state->boss.dashCooldownMs = BOSS_DASH_COOLDOWN_MS;
        for (ti = 0; ti < state->telegraphCount; ) {
            if (state->telegraphs[ti].kind == 0) {
                state->telegraphs[ti] = state->telegraphs[--state->telegraphCount];
            } else {
                ti++;
            }
        }
    }
    console_play_sound(SND_HIT_BOSS, state->soundMuted);

    /* Knock back 1 tile if empty. */
    kr = state->boss.row + pushDr;
    kc = state->boss.col + pushDc;
    if (in_bounds(kr, kc) && state->board[kr][kc] == CELL_EMPTY &&
        !(kr == state->snoopy.row && kc == state->snoopy.col)) {
        state->boss.row = kr;
        state->boss.col = kc;
    }

    if (state->boss.hp == 0) {
        defeat_boss(state);
        return;
    }
    if (state->boss.hp <= 2 && !state->boss.phase2Triggered) {
        spawn_boss_phase2(state);
        phaseChanged = 1;
    }
    if (state->boss.hp <= 1 && !state->boss.phase3Triggered) {
        spawn_boss_phase3(state);
        phaseChanged = 1;
    }

    if (!phaseChanged) {
        char buf[MAX_TOAST_LEN];
        snprintf(buf, sizeof(buf), "%s Red Baron HP: %d/%d (Stunned!)",
                 hitMsg, state->boss.hp, state->boss.maxHp);
        set_toast(state, buf);
    }
}

/**
 * @brief Resolves a Surprise Crate (10) effect when smashed by Snoopy.
 * @param state [IN/OUT] Active GameState receiving power-up or malus.
 */
static void trigger_surprise_effect(GameState *state)
{
    unsigned int roll = level_next_rng(state) % 100;
    int freezeDur = (state->difficulty == DIFF_HARDCORE)
                    ? POWERUP_FREEZE_HARD_MS : POWERUP_FREEZE_NORMAL_MS;
    int shieldDur = (state->difficulty == DIFF_HARDCORE)
                    ? POWERUP_SHIELD_HARD_MS : POWERUP_SHIELD_NORMAL_MS;

    /* In Boss Fight, guarantee Attack Charges are readily accessible. */
    if (state->boss.active) {
        if (state->attackCharges == 0 || roll < 45) {
            state->attackCharges++;
            console_play_sound(SND_POWERUP, state->soundMuted);
            set_toast(state, "SURPRISE: +1 Attack Charge! Aim at Red Baron & press [F]!");
            return;
        }
        if (roll < 68) {
            state->freezeTimerMs = freezeDur;
            console_play_sound(SND_POWERUP, state->soundMuted);
            set_toast(state, "SURPRISE: Freeze Clock! Enemies & timer frozen!");
            return;
        }
        if (roll < 88) {
            state->shieldTimerMs = shieldDur;
            console_play_sound(SND_POWERUP, state->soundMuted);
            set_toast(state, "SURPRISE: Invincibility Shield active!");
            return;
        }
        if (state->lives < MAX_LIVES) {
            state->lives++;
            console_play_sound(SND_POWERUP, state->soundMuted);
            set_toast(state, "SURPRISE: +1 Extra Life!");
        } else {
            state->totalScore += BONUS_SURPRISE_POINTS;
            console_play_sound(SND_POWERUP, state->soundMuted);
            set_toast(state, "SURPRISE: +500 Bonus Points!");
        }
        return;
    }

    /* Standard levels: mix of helpful buffs and small risk malus. */
    if (roll < 25) {
        state->freezeTimerMs = freezeDur;
        console_play_sound(SND_POWERUP, state->soundMuted);
        set_toast(state, "SURPRISE: Freeze Clock! Ball & timer frozen!");
    } else if (roll < 50) {
        state->shieldTimerMs = shieldDur;
        console_play_sound(SND_POWERUP, state->soundMuted);
        set_toast(state, "SURPRISE: Invincibility Shield active!");
    } else if (roll < 65) {
        if (state->lives < MAX_LIVES) {
            state->lives++;
            set_toast(state, "SURPRISE: +1 Extra Life!");
        } else {
            state->totalScore += BONUS_SURPRISE_POINTS;
            set_toast(state, "SURPRISE: Max Lives -> +500 Bonus Points!");
        }
        console_play_sound(SND_POWERUP, state->soundMuted);
    } else if (roll < 85) {
        state->totalScore += BONUS_SURPRISE_POINTS;
        console_play_sound(SND_POWERUP, state->soundMuted);
        set_toast(state, "SURPRISE: +500 Bonus Points!");
    } else if (roll < 93) {
        state->remainingMs -= MALUS_TIME_PENALTY_MS;
        if (state->remainingMs < 1000) {
            state->remainingMs = 1000;
        }
        console_play_sound(SND_MALUS, state->soundMuted);
        set_toast(state, "MALUS: Trap Fuse! -5 seconds on timer!");
    } else {
        state->hasteTimerMs = POWERUP_HASTE_MS;
        console_play_sound(SND_MALUS, state->soundMuted);
        set_toast(state, "MALUS: Ball Overdrive! Balls speed up temporarily!");
    }
}

/**
 * @brief Pushes a single-use Push-Once block (6) one cell forward and locks it.
 * @param state [IN/OUT] Active GameState.
 * @param nr    [IN]     Target block row.
 * @param nc    [IN]     Target block col.
 * @param dr    [IN]     Push row delta.
 * @param dc    [IN]     Push col delta.
 * @return 1 if block moved and Snoopy stepped forward, 0 if blocked.
 */
static int handle_push_once(GameState *state, int nr, int nc, int dr, int dc)
{
    int pr = nr + dr;
    int pc = nc + dc;
    if (state->pushUsed[nr][nc] || !in_bounds(pr, pc) ||
        state->board[pr][pc] != CELL_EMPTY ||
        is_occupied_by_enemy(state, pr, pc)) {
        return 0;
    }
    state->board[pr][pc] = CELL_PUSH_ONCE;
    state->pushUsed[pr][pc] = 1;
    state->board[nr][nc] = CELL_EMPTY;
    state->snoopy.row = nr;
    state->snoopy.col = nc;
    console_play_sound(SND_PUSH, state->soundMuted);
    check_entity_collisions(state);
    return 1;
}

/**
 * @brief Slides an Auto-Push block (2) in Snoopy's push direction until blocked
 *        or crushing The Red Baron Boss.
 * @param state [IN/OUT] Active GameState.
 * @param nr    [IN]     Target block row.
 * @param nc    [IN]     Target block col.
 * @param dr    [IN]     Push row delta.
 * @param dc    [IN]     Push col delta.
 * @return 1 if block slid or crushed the Boss, 0 if blocked.
 */
static int handle_sliding_block(GameState *state, int nr, int nc, int dr, int dc)
{
    int sr = nr;
    int sc = nc;
    int hitBoss = 0;

    while (in_bounds(sr + dr, sc + dc)) {
        int aheadR = sr + dr;
        int aheadC = sc + dc;
        if (state->boss.active &&
            aheadR == state->boss.row && aheadC == state->boss.col) {
            hitBoss = 1;
            break;
        }
        if (state->board[aheadR][aheadC] != CELL_EMPTY ||
            is_occupied_by_enemy(state, aheadR, aheadC)) {
            break;
        }
        sr = aheadR;
        sc = aheadC;
    }

    if (!hitBoss && sr == nr && sc == nc) {
        return 0;
    }

    /* Prevent instant multi-hit mashing when stationary block is pinned against Boss. */
    if (hitBoss && sr == nr && sc == nc && state->boss.stunTimerMs > 0) {
        return 0;
    }

    state->board[nr][nc] = CELL_EMPTY;
    state->board[sr][sc] = CELL_PUSH_AUTO;
    if (sr != nr || sc != nc) {
        state->snoopy.row = nr;
        state->snoopy.col = nc;
        console_play_sound(SND_SLIDE, state->soundMuted);
    }
    if (hitBoss) {
        damage_boss(state, 1, dr, dc, "SLIDING BLOCK CRUSH!");
    }
    check_entity_collisions(state);
    return 1;
}

int game_move_snoopy(GameState *state, Direction dir)
{
    int dr, dc, nr, nc, cell;

    if (!state || state->playerDead || state->levelWon || state->paused) {
        return 0;
    }

    state->facing = dir;
    dir_to_delta(dir, &dr, &dc);
    nr = state->snoopy.row + dr;
    nc = state->snoopy.col + dc;

    if (!in_bounds(nr, nc)) {
        return 0;
    }

    cell = state->board[nr][nc];

    if (cell == CELL_TRAP) {
        if (state->shieldTimerMs > 0) {
            state->snoopy.row = nr;
            state->snoopy.col = nc;
            set_toast(state, "Shield protected Snoopy from Trap!");
            check_entity_collisions(state);
            return 1;
        }
        trigger_player_hit(state, "Stepped on a deadly trap!", 0);
        return 1;
    }

    if (cell == CELL_WALL || cell == CELL_BREAKABLE ||
        cell == CELL_SURPRISE || cell == CELL_BOSS_CAGE ||
        (cell == CELL_BLINK && state->blinkVisible)) {
        return 0;
    }

    if (cell == CELL_PUSH_ONCE) {
        return handle_push_once(state, nr, nc, dr, dc);
    }
    if (cell == CELL_PUSH_AUTO) {
        return handle_sliding_block(state, nr, nc, dr, dc);
    }

    /* Walk onto target tile. */
    state->snoopy.row = nr;
    state->snoopy.col = nc;

    if (cell == CELL_BIRD) {
        state->board[nr][nc] = CELL_EMPTY;
        state->birdsRemaining--;
        console_play_sound(SND_BIRD, state->soundMuted);
        if (state->birdsRemaining <= 0) {
            state->birdsRemaining = 0;
            state->levelWon = 1;
            set_toast(state, "ALL 4 BIRDS RESCUED! Level Complete!");
        } else {
            char msg[MAX_TOAST_LEN];
            snprintf(msg, sizeof(msg), "Woodstock friend rescued! (%d/%d)",
                     BIRDS_PER_LEVEL - state->birdsRemaining, BIRDS_PER_LEVEL);
            set_toast(state, msg);
        }
    } else if (cell == CELL_PORTAL_A || cell == CELL_PORTAL_B) {
        int destType = (cell == CELL_PORTAL_A) ? CELL_PORTAL_B : CELL_PORTAL_A;
        int pr, pc;
        if (level_find_tile(state, destType, &pr, &pc)) {
            state->snoopy.row = pr;
            state->snoopy.col = pc;
            console_play_sound(SND_PORTAL, state->soundMuted);
            set_toast(state, "Warped through Teleporter!");
        }
    }

    check_entity_collisions(state);
    return 1;
}

int game_break_adjacent(GameState *state)
{
    int dr, dc, tr, tc, cell;
    if (!state || state->playerDead || state->levelWon || state->paused) {
        return 0;
    }

    dir_to_delta(state->facing, &dr, &dc);
    tr = state->snoopy.row + dr;
    tc = state->snoopy.col + dc;

    if (!in_bounds(tr, tc)) {
        return 0;
    }

    cell = state->board[tr][tc];
    if (cell == CELL_BREAKABLE) {
        state->board[tr][tc] = CELL_EMPTY;
        console_play_sound(SND_BREAK, state->soundMuted);
        return 1;
    }
    if (cell == CELL_SURPRISE) {
        state->board[tr][tc] = CELL_EMPTY;
        trigger_surprise_effect(state);
        return 1;
    }
    return 0;
}

int game_fire_projectile(GameState *state)
{
    int i, dr, dc;
    if (!state || state->playerDead || state->levelWon || state->paused) {
        return 0;
    }
    if (state->attackCharges <= 0) {
        set_toast(state, "No Attack Charges! Break Mystery Crates [*] first!");
        return 0;
    }

    for (i = 0; i < MAX_PROJECTILES; i++) {
        if (!state->projectiles[i].active) {
            dir_to_delta(state->facing, &dr, &dc);
            state->attackCharges--;
            state->projectiles[i].row = state->snoopy.row;
            state->projectiles[i].col = state->snoopy.col;
            state->projectiles[i].dRow = dr;
            state->projectiles[i].dCol = dc;
            state->projectiles[i].active = 1;
            console_play_sound(SND_FIRE, state->soundMuted);
            set_toast(state, "Bark Shot fired!");
            return 1;
        }
    }
    return 0;
}

void game_update_balls(GameState *state)
{
    int i;
    if (!state) {
        return;
    }

    for (i = 0; i < state->ballCount; i++) {
        Ball *b = &state->balls[i];
        int nr, nc, tile;
        if (!b->active) {
            continue;
        }

        nr = b->row + b->dRow;
        nc = b->col + b->dCol;

        if (nr < 0 || nr >= BOARD_ROWS) {
            b->dRow = -b->dRow;
            nr = b->row + b->dRow;
        }
        if (nc < 0 || nc >= BOARD_COLS) {
            b->dCol = -b->dCol;
            nc = b->col + b->dCol;
        }

        b->row = nr;
        b->col = nc;

        /* Ball can also ride Teleporter Portals. */
        if (in_bounds(nr, nc)) {
            tile = state->board[nr][nc];
            if (tile == CELL_PORTAL_A || tile == CELL_PORTAL_B) {
                int destType = (tile == CELL_PORTAL_A) ? CELL_PORTAL_B : CELL_PORTAL_A;
                int pr, pc;
                if (level_find_tile(state, destType, &pr, &pc)) {
                    b->row = pr;
                    b->col = pc;
                }
            }
        }
    }
}

void game_update_blink(GameState *state)
{
    int i;
    if (!state) {
        return;
    }
    /* Defer re-solidification while Snoopy, Boss, or any Minion stands inside a blink tile. */
    if (!state->blinkVisible) {
        if (in_bounds(state->snoopy.row, state->snoopy.col) &&
            state->board[state->snoopy.row][state->snoopy.col] == CELL_BLINK) {
            return;
        }
        if (state->boss.active && in_bounds(state->boss.row, state->boss.col) &&
            state->board[state->boss.row][state->boss.col] == CELL_BLINK) {
            return;
        }
        for (i = 0; i < state->minionCount; i++) {
            if (state->minions[i].active &&
                in_bounds(state->minions[i].row, state->minions[i].col) &&
                state->board[state->minions[i].row][state->minions[i].col] == CELL_BLINK) {
                return;
            }
        }
    }
    state->blinkVisible = !state->blinkVisible;
}

/**
 * @brief Advances active player projectiles and resolves Boss/Minion hits.
 * @param state [IN/OUT] Active GameState.
 */
static void update_projectiles(GameState *state)
{
    int i, k;
    for (i = 0; i < MAX_PROJECTILES; i++) {
        Projectile *p = &state->projectiles[i];
        int nr, nc, cell;
        if (!p->active) {
            continue;
        }

        nr = p->row + p->dRow;
        nc = p->col + p->dCol;
        if (!in_bounds(nr, nc)) {
            p->active = 0;
            continue;
        }

        cell = state->board[nr][nc];
        if (cell == CELL_WALL || cell == CELL_BOSS_CAGE ||
            cell == CELL_PUSH_ONCE || cell == CELL_PUSH_AUTO ||
            (cell == CELL_BLINK && state->blinkVisible)) {
            p->active = 0;
            continue;
        }

        p->row = nr;
        p->col = nc;

        /* Hit The Red Baron? */
        if (state->boss.active &&
            state->boss.row == nr && state->boss.col == nc) {
            p->active = 0;
            damage_boss(state, 1, p->dRow, p->dCol, "BARK SHOT HIT!");
            continue;
        }

        /* Hit a Scout Minion? */
        for (k = 0; k < state->minionCount; k++) {
            if (state->minions[k].active &&
                state->minions[k].row == nr && state->minions[k].col == nc) {
                state->minions[k].active = 0;
                p->active = 0;
                console_play_sound(SND_BREAK, state->soundMuted);
                set_toast(state, "Scout Biplane shot down!");
                break;
            }
        }
    }
}

/**
 * @brief Checks if an enemy (Boss or Minion) can occupy tile (r, c).
 * @param state [IN] Current GameState.
 * @param r     [IN] Row coordinate.
 * @param c     [IN] Column coordinate.
 * @return 1 if walkable for enemies, 0 otherwise.
 */
static int is_enemy_passable(const GameState *state, int r, int c)
{
    int cell;
    if (!in_bounds(r, c)) {
        return 0;
    }
    cell = state->board[r][c];
    return cell == CELL_EMPTY || cell == CELL_TRAP ||
           (cell == CELL_BLINK && !state->blinkVisible);
}

/**
 * @brief Updates Scout Biplane minions in Boss Phase 3.
 * @param state [IN/OUT] Active GameState.
 */
static void update_minions(GameState *state)
{
    int i;
    for (i = 0; i < state->minionCount; i++) {
        Minion *m = &state->minions[i];
        int nr, nc;
        if (!m->active) {
            continue;
        }
        nr = m->row + m->dRow;
        nc = m->col + m->dCol;
        if (!is_enemy_passable(state, nr, nc)) {
            m->dRow = -m->dRow;
            m->dCol = -m->dCol;
            nr = m->row + m->dRow;
            nc = m->col + m->dCol;
            if (!is_enemy_passable(state, nr, nc)) {
                continue;
            }
        }
        m->row = nr;
        m->col = nc;
    }
}

/**
 * @brief Updates Boss telegraphs, periodic supply respawns, and Red Baron AI.
 * @param state     [IN/OUT] Active GameState.
 * @param elapsedMs [IN]     Delta milliseconds.
 */
static void update_boss(GameState *state, int elapsedMs)
{
    BossState *b = &state->boss;
    int moveInterval;
    int i;

    if (!b->active) {
        return;
    }

    if (b->flashTimerMs > 0) {
        b->flashTimerMs -= elapsedMs;
        if (b->flashTimerMs < 0) b->flashTimerMs = 0;
    }

    /* Always tick down telegraphs & supply respawns even while Boss is stunned. */
    for (i = 0; i < state->telegraphCount; ) {
        state->telegraphs[i].timerMs -= elapsedMs;
        if (state->telegraphs[i].timerMs <= 0) {
            int tr = state->telegraphs[i].row;
            int tc = state->telegraphs[i].col;
            int kind = state->telegraphs[i].kind;
            state->telegraphs[i] = state->telegraphs[--state->telegraphCount];

            if (kind == 1 && state->board[tr][tc] == CELL_EMPTY &&
                !(tr == state->snoopy.row && tc == state->snoopy.col)) {
                state->board[tr][tc] = CELL_TRAP;
            }
        } else {
            i++;
        }
    }

    b->supplyAccumMs += elapsedMs;
    if (b->supplyAccumMs >= BOSS_SUPPLY_RESPAWN_MS) {
        int r, c, surpriseCount = 0;
        b->supplyAccumMs = 0;
        for (r = 0; r < BOARD_ROWS; r++) {
            for (c = 0; c < BOARD_COLS; c++) {
                if (state->board[r][c] == CELL_SURPRISE) {
                    surpriseCount++;
                }
            }
        }
        if (surpriseCount < 2 && pick_safe_empty_cell(state, 2, &r, &c)) {
            state->board[r][c] = CELL_SURPRISE;
            set_toast(state, "Supply Crate [*] air-dropped into the arena!");
        }
    }

    if (b->stunTimerMs > 0) {
        b->stunTimerMs -= elapsedMs;
        if (b->stunTimerMs < 0) b->stunTimerMs = 0;
        return;
    }

    /* Phase 3 telegraphed dash attack. */
    if (b->phase == 3) {
        if (b->dashTelegraphMs > 0) {
            b->dashTelegraphMs -= elapsedMs;
            if (b->dashTelegraphMs <= 0) {
                int step;
                for (step = 0; step < 3; step++) {
                    int nr = b->row + b->dashDirRow;
                    int nc = b->col + b->dashDirCol;
                    if (!is_enemy_passable(state, nr, nc)) {
                        break;
                    }
                    b->row = nr;
                    b->col = nc;
                    if (b->row == state->snoopy.row && b->col == state->snoopy.col) {
                        break;
                    }
                }
                b->dashCooldownMs = BOSS_DASH_COOLDOWN_MS;
            }
            return;
        }

        b->dashCooldownMs -= elapsedMs;
        if (b->dashCooldownMs <= 0) {
            int dr = state->snoopy.row - b->row;
            int dc = state->snoopy.col - b->col;
            int candR[2], candC[2];
            int attempt, step, telegraphed = 0;

            if (abs(dr) >= abs(dc)) {
                candR[0] = (dr >= 0) ? 1 : -1; candC[0] = 0;
                candR[1] = 0; candC[1] = (dc >= 0) ? 1 : -1;
            } else {
                candR[0] = 0; candC[0] = (dc >= 0) ? 1 : -1;
                candR[1] = (dr >= 0) ? 1 : -1; candC[1] = 0;
            }

            for (attempt = 0; attempt < 2; attempt++) {
                if (is_enemy_passable(state, b->row + candR[attempt],
                                      b->col + candC[attempt])) {
                    b->dashDirRow = candR[attempt];
                    b->dashDirCol = candC[attempt];
                    b->dashTelegraphMs = BOSS_TELEGRAPH_MS;
                    for (step = 1; step <= 3; step++) {
                        int tr = b->row + b->dashDirRow * step;
                        int tc = b->col + b->dashDirCol * step;
                        if (!is_enemy_passable(state, tr, tc)) {
                            break;
                        }
                        add_telegraph(state, tr, tc, BOSS_TELEGRAPH_MS, 0);
                    }
                    telegraphed = 1;
                    break;
                }
            }
            if (telegraphed) {
                set_toast(state, "WARNING [!]: Red Baron is lining up a Dash!");
                return;
            }
            b->dashCooldownMs = 1000;
        }
    }

    /* Standard Boss pursuit movement toward Snoopy. */
    if (state->difficulty == DIFF_HARDCORE) {
        moveInterval = (b->phase == 3) ? BOSS_MOVE_P3_HARD_MS : BOSS_MOVE_P1_HARD_MS;
    } else {
        moveInterval = (b->phase == 3) ? BOSS_MOVE_P3_NORMAL_MS : BOSS_MOVE_P1_NORMAL_MS;
    }

    b->moveAccumMs += elapsedMs;
    if (b->moveAccumMs >= moveInterval) {
        int dr = state->snoopy.row - b->row;
        int dc = state->snoopy.col - b->col;
        int stepR = (dr > 0) ? 1 : ((dr < 0) ? -1 : 0);
        int stepC = (dc > 0) ? 1 : ((dc < 0) ? -1 : 0);
        b->moveAccumMs = 0;

        /* Try dominant axis toward Snoopy first, then alternate axis. */
        if (abs(dr) >= abs(dc) && stepR != 0 &&
            is_enemy_passable(state, b->row + stepR, b->col)) {
            b->row += stepR;
        } else if (stepC != 0 &&
                   is_enemy_passable(state, b->row, b->col + stepC)) {
            b->col += stepC;
        } else if (stepR != 0 &&
                   is_enemy_passable(state, b->row + stepR, b->col)) {
            b->row += stepR;
        }
    }
}

void game_tick(GameState *state, int elapsedMs)
{
    int ballInterval, blinkInterval, minionInterval;

    if (!state || elapsedMs <= 0 || state->playerDead || state->levelWon) {
        return;
    }

    if (state->toastTimerMs > 0) {
        state->toastTimerMs -= elapsedMs;
        if (state->toastTimerMs <= 0) {
            state->toastTimerMs = 0;
            state->toastMessage[0] = '\0';
        }
    }

    if (state->paused) {
        return;
    }

    if (state->shieldTimerMs > 0) {
        state->shieldTimerMs -= elapsedMs;
        if (state->shieldTimerMs < 0) state->shieldTimerMs = 0;
    }
    if (state->hasteTimerMs > 0) {
        state->hasteTimerMs -= elapsedMs;
        if (state->hasteTimerMs < 0) state->hasteTimerMs = 0;
    }

    /* Projectiles always fly smoothly even during Freeze Clock. */
    state->projAccumMs += elapsedMs;
    while (state->projAccumMs >= PROJECTILE_STEP_MS) {
        state->projAccumMs -= PROJECTILE_STEP_MS;
        update_projectiles(state);
    }

    if (state->freezeTimerMs > 0) {
        state->freezeTimerMs -= elapsedMs;
        if (state->freezeTimerMs < 0) state->freezeTimerMs = 0;
        check_entity_collisions(state);
        return;
    }

    /* Countdown timer (not blocked by Invincibility Shield) */
    state->remainingMs -= elapsedMs;
    if (state->remainingMs <= 0) {
        state->remainingMs = 0;
        trigger_player_hit(state, "Time's up! 120 seconds elapsed.", 1);
        return;
    }

    /* Ball physics */
    ballInterval = (state->difficulty == DIFF_HARDCORE)
                   ? BALL_INTERVAL_HARD_MS : BALL_INTERVAL_NORMAL_MS;
    if (state->hasteTimerMs > 0) {
        ballInterval = (ballInterval * 2) / 3;
    }
    state->ballAccumMs += elapsedMs;
    if (state->ballAccumMs >= ballInterval) {
        state->ballAccumMs %= ballInterval;
        game_update_balls(state);
    }

    /* Blinking blocks */
    blinkInterval = (state->difficulty == DIFF_HARDCORE)
                    ? BLINK_INTERVAL_HARD_MS : BLINK_INTERVAL_NORMAL_MS;
    state->blinkAccumMs += elapsedMs;
    if (state->blinkAccumMs >= blinkInterval) {
        state->blinkAccumMs %= blinkInterval;
        game_update_blink(state);
    }

    /* Boss & Minions (Level 5) */
    if (state->boss.active) {
        update_boss(state, elapsedMs);
    }
    if (state->minionCount > 0) {
        minionInterval = (state->difficulty == DIFF_HARDCORE)
                         ? MINION_INTERVAL_HARD_MS : MINION_INTERVAL_NORMAL_MS;
        state->minionAccumMs += elapsedMs;
        if (state->minionAccumMs >= minionInterval) {
            state->minionAccumMs %= minionInterval;
            update_minions(state);
        }
    }

    check_entity_collisions(state);
}

int game_compute_level_score(const GameState *state)
{
    int secLeft, points;
    if (!state || state->remainingMs <= 0) {
        return 0;
    }
    secLeft = (state->remainingMs + 999) / 1000;
    points = secLeft * SCORE_PER_SECOND;
    if (state->difficulty == DIFF_HARDCORE) {
        points = (points * HARDCORE_SCORE_NUM) / HARDCORE_SCORE_DEN;
    }
    return points;
}

/**
 * @brief Displays end-of-run summary (Victory or Game Over) and saves high score.
 * @param state   [IN] Final GameState.
 * @param victory [IN] Non-zero for victory screen, 0 for Game Over.
 */
static void handle_run_end(const GameState *state, int victory)
{
    ScoreEntry top[5];
    int topCount;
    char initials[4];

    audio_set_music(MUSIC_NONE);
    audio_set_paused(0);

    if (state->totalScore > 0) {
        topCount = save_load_top_scores(top, 5);
        if (console_read_arcade_initials(state->totalScore, state->difficulty,
                                         victory, top, topCount, initials)) {
            save_add_score(initials, state->totalScore, state->difficulty);
        }
        return;
    }

    console_clear();
    console_set_color(victory ? COL_YELLOW : COL_RED);
    printf("\n   +------------------------------------------------------------------+\n");
    printf("   |%s|\n",
           victory ? "                VICTORY! WOODSTOCK & FLOCK SAVED!                 "
                   : "                     GAME OVER - OUT OF LIVES                     ");
    printf("   +------------------------------------------------------------------+\n\n");
    console_set_color(COL_WHITE);
    printf("   Final Score : %06d points\n", state->totalScore);
    printf("   Difficulty  : %s\n\n",
           (state->difficulty == DIFF_HARDCORE) ? "Hardcore (1.5x)" : "Normal (1.0x)");
    console_set_color(COL_LIGHT_GRAY);
    printf("   Press any key to return to the Main Menu...");
    console_wait_key();
}

void game_run_session(GameState *state)
{
    ULONGLONG prevTick = GetTickCount64();
    int attemptStartScore;

    if (!state) {
        return;
    }

    attemptStartScore = state->totalScore;
    console_clear();
    audio_set_paused(0);
    audio_set_muted(state->soundMuted);
    audio_set_music(state->boss.active ? MUSIC_BOSS : MUSIC_LEVEL);
    if (state->remainingMs == LEVEL_TIME_MS) {
        console_show_level_intro(state);
        prevTick = GetTickCount64();
    }

    while (!state->quitToMenu) {
        ULONGLONG nowTick;
        int elapsedMs;
        InputAction action;

        console_render_game(state);
        Sleep(FRAME_SLEEP_MS);

        nowTick = GetTickCount64();
        elapsedMs = (int)(nowTick - prevTick);
        prevTick = nowTick;
        if (elapsedMs < 0) {
            elapsedMs = 0;
        } else if (elapsedMs > 250) {
            elapsedMs = 250;
        }

        while ((action = console_poll_action()) != ACT_NONE &&
               !state->playerDead && !state->levelWon) {
            switch (action) {
            case ACT_QUIT:
                audio_set_paused(0);
                state->quitToMenu = 1;
                return;
            case ACT_PAUSE:
                state->paused = !state->paused;
                audio_set_paused(state->paused);
                break;
            case ACT_MUTE:
                state->soundMuted = !state->soundMuted;
                audio_set_muted(state->soundMuted);
                set_toast(state, state->soundMuted ? "Sound Muted." : "Sound Enabled.");
                break;
            case ACT_SAVE: {
                char saveName[32];
                console_clear();
                console_set_color(COL_CYAN);
                printf("\n  === SAVE GAME ===\n\n");
                console_set_color(COL_DARK_GRAY);
                printf("  (Press Esc to cancel and resume playing)\n\n");
                if (!console_read_field("  Save slot name (A-Z, 0-9): ",
                                        saveName, 20, 1, 0)) {
                    console_clear();
                    prevTick = GetTickCount64();
                    break;
                }
                if (save_write_game(state, saveName)) {
                    console_set_color(COL_GREEN);
                    printf("\n  Game saved to saves/%s.sav!\n", saveName);
                    console_set_color(COL_LIGHT_GRAY);
                    printf("  Press any key to return to Main Menu...");
                    console_wait_key();
                    audio_set_paused(0);
                    state->quitToMenu = 1;
                    return;
                }
                console_set_color(COL_RED);
                printf("\n  Failed to save game (invalid name or I/O error).\n");
                console_set_color(COL_LIGHT_GRAY);
                printf("  Press any key to resume playing...");
                console_wait_key();
                console_clear();
                prevTick = GetTickCount64();
                break;
            }
            case ACT_UP:    game_move_snoopy(state, DIR_UP); break;
            case ACT_DOWN:  game_move_snoopy(state, DIR_DOWN); break;
            case ACT_LEFT:  game_move_snoopy(state, DIR_LEFT); break;
            case ACT_RIGHT: game_move_snoopy(state, DIR_RIGHT); break;
            case ACT_BREAK: game_break_adjacent(state); break;
            case ACT_FIRE:  game_fire_projectile(state); break;
            default: break;
            }
        }

        game_tick(state, elapsedMs);

        if (state->playerDead) {
            console_render_game(state);
            state->lives--;
            Sleep(900);

            if (state->lives <= 0) {
                console_play_sound(SND_GAMEOVER, state->soundMuted);
                handle_run_end(state, 0);
                return;
            }

            console_clear();
            console_set_color(COL_RED);
            printf("\n  Life Lost: %s\n", state->deathReason);
            console_set_color(COL_WHITE);
            printf("  Remaining Lives: %d\n", state->lives);
            printf("\n  Press any key to restart level...");
            console_wait_key();

            /* Restore level-entry score to prevent score farming across retries. */
            state->totalScore = attemptStartScore;

            if (state->isSeedLevel) {
                char seedCopy[MAX_SEED_LEN + 1];
                strcpy(seedCopy, state->seedString);
                if (!level_generate_from_seed(state, seedCopy)) {
                    audio_set_paused(0);
                    return;
                }
            } else if (!level_load_campaign(state, state->levelIndex)) {
                audio_set_paused(0);
                console_clear();
                console_set_color(COL_RED);
                printf("\n  Error reloading Level %d.\n", state->levelIndex);
                console_set_color(COL_LIGHT_GRAY);
                printf("  Press any key to return to Main Menu...");
                console_wait_key();
                return;
            }
            audio_set_paused(0);
            state->paused = 0;
            audio_set_music(state->boss.active ? MUSIC_BOSS : MUSIC_LEVEL);
            console_show_level_intro(state);
            console_clear();
            prevTick = GetTickCount64();
        } else if (state->levelWon) {
            int gained = game_compute_level_score(state);
            state->totalScore += gained;
            console_play_sound(SND_VICTORY, state->soundMuted);

            if (state->isSeedLevel || state->levelIndex >= CAMPAIGN_LEVEL_COUNT) {
                handle_run_end(state, 1);
                return;
            }

            console_clear();
            console_set_color(COL_GREEN);
            printf("\n   +------------------------------------------------------------------+\n");
            printf("   |                 LEVEL %d CLEARED!   +%06d POINTS                |\n",
                   state->levelIndex, gained);
            printf("   +------------------------------------------------------------------+\n\n");
            console_set_color(COL_WHITE);
            printf("   Cumulative Score    : %06d points\n", state->totalScore);
            console_set_color(COL_YELLOW);
            printf("   Next Level Password : %s\n\n",
                   level_get_password(state->levelIndex + 1));
            console_set_color(COL_LIGHT_GRAY);
            printf("   Press any key to enter Level %d...", state->levelIndex + 1);
            console_wait_key();

            if (!level_load_campaign(state, state->levelIndex + 1)) {
                audio_set_paused(0);
                console_clear();
                console_set_color(COL_RED);
                printf("\n  Error loading Level %d.\n", state->levelIndex + 1);
                console_set_color(COL_LIGHT_GRAY);
                printf("  Press any key to return to Main Menu...");
                console_wait_key();
                return;
            }
            attemptStartScore = state->totalScore;
            audio_set_paused(0);
            state->paused = 0;
            audio_set_music(state->boss.active ? MUSIC_BOSS : MUSIC_LEVEL);
            console_show_level_intro(state);
            console_clear();
            prevTick = GetTickCount64();
        }
    }
}
