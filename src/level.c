/**
 * @file level.c
 * @brief Implementation of text level parsing, validation, password registry,
 *        BFS reachability analysis, and procedural seed generation.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <windows.h>
#include "level.h"

/* Campaign level metadata (unique password and descriptive title per level). */
static const char * const CAMPAIGN_PASSWORDS[CAMPAIGN_LEVEL_COUNT] = {
    "DOGHOUSE",
    "WOODSTOCK",
    "ICEBLOCK",
    "BLINKER",
    "REDBARON"
};

static const char * const CAMPAIGN_TITLES[CAMPAIGN_LEVEL_COUNT] = {
    "The Doghouse Garden",
    "Locked Corridors",
    "Frozen Ricochet",
    "Phasing Labyrinth",
    "Red Baron's Lair"
};

/**
 * @brief Case-insensitive ASCII string comparison helper (C11 portable).
 * @param a [IN] First null-terminated string.
 * @param b [IN] Second null-terminated string.
 * @return 0 if equal ignoring ASCII case, non-zero otherwise.
 */
static int str_icmp(const char *a, const char *b)
{
    unsigned char ca, cb;
    if (!a || !b) {
        return 1;
    }
    while (*a && *b) {
        ca = (unsigned char)tolower((unsigned char)*a);
        cb = (unsigned char)tolower((unsigned char)*b);
        if (ca != cb) {
            return (int)ca - (int)cb;
        }
        a++;
        b++;
    }
    return (int)tolower((unsigned char)*a) - (int)tolower((unsigned char)*b);
}

/**
 * @brief Resets level-local runtime fields in GameState while keeping persistent
 *        campaign progress (lives, totalScore, difficulty, soundMuted).
 * @param state [IN/OUT] GameState to clear for a fresh level start.
 */
static void reset_level_fields(GameState *state)
{
    int r, c, k;

    for (r = 0; r < BOARD_ROWS; r++) {
        for (c = 0; c < BOARD_COLS; c++) {
            state->board[r][c] = CELL_EMPTY;
            state->blinkMask[r][c] = 0;
            state->pushUsed[r][c] = 0;
        }
    }

    state->blinkVisible = 1;
    state->snoopy.row = BOARD_ROWS / 2;
    state->snoopy.col = BOARD_COLS / 2;
    state->facing = DIR_RIGHT;

    state->ballCount = 0;
    for (k = 0; k < MAX_BALLS; k++) {
        state->balls[k].row = 0;
        state->balls[k].col = 0;
        state->balls[k].dRow = 1;
        state->balls[k].dCol = 1;
        state->balls[k].active = 0;
    }

    memset(&state->boss, 0, sizeof(state->boss));
    memset(state->minions, 0, sizeof(state->minions));
    state->minionCount = 0;
    memset(state->projectiles, 0, sizeof(state->projectiles));
    memset(state->telegraphs, 0, sizeof(state->telegraphs));
    state->telegraphCount = 0;

    state->remainingMs = LEVEL_TIME_MS;
    state->birdsRemaining = 0;
    state->attackCharges = 0;
    state->freezeTimerMs = 0;
    state->shieldTimerMs = 0;
    state->hasteTimerMs = 0;

    state->paused = 0;
    state->levelWon = 0;
    state->playerDead = 0;
    state->quitToMenu = 0;
    state->deathReason[0] = '\0';
    state->toastMessage[0] = '\0';
    state->toastTimerMs = 0;

    state->ballAccumMs = 0;
    state->blinkAccumMs = 0;
    state->minionAccumMs = 0;
    state->projAccumMs = 0;

    if (state->rngState == 0) {
        state->rngState = 0x9E3779B9u;
    }
}

/**
 * @brief Computes a 32-bit FNV-1a hash from an arbitrary seed string.
 * @param str [IN] Input seed text.
 * @return Non-zero 32-bit hash value.
 */
static unsigned int fnv1a_hash(const char *str)
{
    unsigned int hash = 2166136261u;
    while (*str) {
        hash ^= (unsigned char)(*str);
        hash *= 16777619u;
        str++;
    }
    return (hash == 0) ? 0x9E3779B9u : hash;
}

/**
 * @brief Finds the partner coordinates of Portal A or Portal B on the board.
 * @param state      [IN]  GameState to search.
 * @param targetType [IN]  CELL_PORTAL_A or CELL_PORTAL_B.
 * @param outRow     [OUT] Destination row if found.
 * @param outCol     [OUT] Destination col if found.
 * @return 1 if found, 0 otherwise.
 */
int level_find_tile(const GameState *state, int cellType, int *outRow, int *outCol)
{
    int r, c;
    if (!state || !outRow || !outCol) {
        return 0;
    }
    for (r = 0; r < BOARD_ROWS; r++) {
        for (c = 0; c < BOARD_COLS; c++) {
            if (state->board[r][c] == cellType) {
                *outRow = r;
                *outCol = c;
                return 1;
            }
        }
    }
    return 0;
}

/**
 * @brief Checks if a tile can be traversed during solvability BFS.
 * @param cell       [IN] CellType ID.
 * @param bossActive [IN] Non-zero if Red Baron Boss is present (cages unlockable).
 * @return 1 if walkable or breakable/unlockable, 0 if permanently blocked.
 */
static int is_bfs_passable(int cell, int bossActive)
{
    return cell == CELL_EMPTY ||
           cell == CELL_BREAKABLE ||
           cell == CELL_BLINK ||
           cell == CELL_BIRD ||
           cell == CELL_SURPRISE ||
           cell == CELL_PORTAL_A ||
           cell == CELL_PORTAL_B ||
           (cell == CELL_BOSS_CAGE && bossActive);
}

unsigned int level_next_rng(GameState *state)
{
    unsigned int x = state->rngState;
    if (x == 0) {
        x = 0x9E3779B9u;
    }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    state->rngState = x;
    return x;
}

const char *level_get_password(int levelIndex)
{
    if (levelIndex < 1 || levelIndex > CAMPAIGN_LEVEL_COUNT) {
        return NULL;
    }
    return CAMPAIGN_PASSWORDS[levelIndex - 1];
}

const char *level_get_title(int levelIndex)
{
    if (levelIndex == 0) {
        return "Procedural Seed Level";
    }
    if (levelIndex < 1 || levelIndex > CAMPAIGN_LEVEL_COUNT) {
        return "Unknown";
    }
    return CAMPAIGN_TITLES[levelIndex - 1];
}

int level_find_by_password(const char *password)
{
    int i;
    if (!password || password[0] == '\0') {
        return 0;
    }
    for (i = 0; i < CAMPAIGN_LEVEL_COUNT; i++) {
        if (str_icmp(password, CAMPAIGN_PASSWORDS[i]) == 0) {
            return i + 1;
        }
    }
    return 0;
}

int level_load_from_file(GameState *state, const char *filepath,
                         char *errMsg, int errLen)
{
    FILE *fp;
    GameState tmp;
    char line[512];
    int r, c;
    int snoopyCount = 0;
    int birdCount = 0;
    int portalACount = 0;
    int portalBCount = 0;
    int bossCount = 0;
    int cageCount = 0;

    if (!state || !filepath) {
        if (errMsg && errLen > 0) {
            snprintf(errMsg, (size_t)errLen, "Invalid arguments.");
        }
        return 0;
    }

    fp = fopen(filepath, "r");
    if (!fp) {
        if (errMsg && errLen > 0) {
            snprintf(errMsg, (size_t)errLen, "Cannot open level file: %s", filepath);
        }
        return 0;
    }

    tmp = *state;
    reset_level_fields(&tmp);

    for (r = 0; r < BOARD_ROWS; r++) {
        const char *p;
        if (fgets(line, sizeof(line), fp) == NULL) {
            fclose(fp);
            if (errMsg && errLen > 0) {
                snprintf(errMsg, (size_t)errLen, "Expected %d rows, ended at row %d.",
                         BOARD_ROWS, r);
            }
            return 0;
        }
        /* Reject lines too long to fit cleanly inside buffer. */
        if (strchr(line, '\n') == NULL && !feof(fp)) {
            fclose(fp);
            if (errMsg && errLen > 0) {
                snprintf(errMsg, (size_t)errLen, "Line %d exceeds maximum length.", r + 1);
            }
            return 0;
        }

        p = line;
        for (c = 0; c < BOARD_COLS; c++) {
            char *endPtr = NULL;
            long parsed;
            while (*p && isspace((unsigned char)*p)) {
                p++;
            }
            if (*p == '\0') {
                fclose(fp);
                if (errMsg && errLen > 0) {
                    snprintf(errMsg, (size_t)errLen,
                             "Too few columns at row %d (col %d).", r + 1, c + 1);
                }
                return 0;
            }
            errno = 0;
            parsed = strtol(p, &endPtr, 10);
            if (endPtr == p || errno == ERANGE ||
                (*endPtr != '\0' && !isspace((unsigned char)*endPtr)) ||
                parsed < CELL_EMPTY || parsed > CELL_BOSS_CAGE) {
                fclose(fp);
                if (errMsg && errLen > 0) {
                    snprintf(errMsg, (size_t)errLen,
                             "Invalid tile value at row %d, col %d.", r + 1, c + 1);
                }
                return 0;
            }
            p = endPtr;

            {
                int val = (int)parsed;
                if (val == CELL_SNOOPY) {
                    snoopyCount++;
                    tmp.snoopy.row = r;
                    tmp.snoopy.col = c;
                    tmp.board[r][c] = CELL_EMPTY;
                } else if (val == CELL_BALL) {
                    if (tmp.ballCount >= MAX_BALLS) {
                        fclose(fp);
                        if (errMsg && errLen > 0) {
                            snprintf(errMsg, (size_t)errLen,
                                     "Too many balls (max %d).", MAX_BALLS);
                        }
                        return 0;
                    }
                    {
                        Ball *b = &tmp.balls[tmp.ballCount];
                        b->row = r;
                        b->col = c;
                        b->dRow = (tmp.ballCount % 2 == 0) ? 1 : -1;
                        b->dCol = (tmp.ballCount % 2 == 0) ? 1 : -1;
                        b->active = 1;
                        tmp.ballCount++;
                    }
                    tmp.board[r][c] = CELL_EMPTY;
                } else if (val == CELL_BOSS) {
                    bossCount++;
                    tmp.boss.active = 1;
                    tmp.boss.row = r;
                    tmp.boss.col = c;
                    tmp.boss.hp = BOSS_MAX_HP;
                    tmp.boss.maxHp = BOSS_MAX_HP;
                    tmp.boss.phase = 1;
                    tmp.boss.dashCooldownMs = BOSS_DASH_COOLDOWN_MS;
                    tmp.board[r][c] = CELL_EMPTY;
                } else {
                    tmp.board[r][c] = val;
                    if (val == CELL_BLINK) {
                        tmp.blinkMask[r][c] = 1;
                    } else if (val == CELL_BIRD) {
                        birdCount++;
                    } else if (val == CELL_PORTAL_A) {
                        portalACount++;
                    } else if (val == CELL_PORTAL_B) {
                        portalBCount++;
                    } else if (val == CELL_BOSS_CAGE) {
                        cageCount++;
                    }
                }
            }
        }

        while (*p && isspace((unsigned char)*p)) {
            p++;
        }
        if (*p != '\0') {
            fclose(fp);
            if (errMsg && errLen > 0) {
                snprintf(errMsg, (size_t)errLen,
                         "Extra tokens on row %d (expected %d columns).",
                         r + 1, BOARD_COLS);
            }
            return 0;
        }
    }

    /* Reject extra non-whitespace rows after BOARD_ROWS. */
    while (fgets(line, sizeof(line), fp) != NULL) {
        const char *p = line;
        while (*p && isspace((unsigned char)*p)) {
            p++;
        }
        if (*p != '\0') {
            fclose(fp);
            if (errMsg && errLen > 0) {
                snprintf(errMsg, (size_t)errLen,
                         "Extra data after row %d.", BOARD_ROWS);
            }
            return 0;
        }
    }
    fclose(fp);

    if (snoopyCount != 1) {
        if (errMsg && errLen > 0) {
            snprintf(errMsg, (size_t)errLen,
                     "Expected exactly 1 Snoopy (7), found %d.", snoopyCount);
        }
        return 0;
    }
    if (birdCount != BIRDS_PER_LEVEL) {
        if (errMsg && errLen > 0) {
            snprintf(errMsg, (size_t)errLen,
                     "Expected %d birds (9), found %d.", BIRDS_PER_LEVEL, birdCount);
        }
        return 0;
    }
    if ((portalACount > 0 || portalBCount > 0) &&
        (portalACount != 1 || portalBCount != 1)) {
        if (errMsg && errLen > 0) {
            snprintf(errMsg, (size_t)errLen,
                     "Teleporters must come in one linked pair (11 and 12).");
        }
        return 0;
    }
    if (bossCount > 1) {
        if (errMsg && errLen > 0) {
            snprintf(errMsg, (size_t)errLen,
                     "Expected at most 1 Boss (13), found %d.", bossCount);
        }
        return 0;
    }
    if (cageCount > 0 && bossCount == 0) {
        if (errMsg && errLen > 0) {
            snprintf(errMsg, (size_t)errLen,
                     "Boss Cages (14) require a Boss (13) in the level.");
        }
        return 0;
    }

    tmp.birdsRemaining = birdCount;
    *state = tmp;
    return 1;
}

int level_load_campaign(GameState *state, int levelIndex)
{
    const char *prefixes[] = { LEVELS_DIR, "../" LEVELS_DIR };
    char path[MAX_PATH_LEN];
    int i;

    if (!state || levelIndex < 1 || levelIndex > CAMPAIGN_LEVEL_COUNT) {
        return 0;
    }

    state->isSeedLevel = 0;
    state->seedString[0] = '\0';
    state->levelIndex = levelIndex;
    state->rngState = fnv1a_hash(CAMPAIGN_PASSWORDS[levelIndex - 1]) ^ 0xA5A55A5Au;

    for (i = 0; i < 2; i++) {
        snprintf(path, sizeof(path), "%s/level%d.txt", prefixes[i], levelIndex);
        if (level_load_from_file(state, path, NULL, 0)) {
            if (state->boss.active) {
                snprintf(state->toastMessage, sizeof(state->toastMessage),
                         "THE RED BARON AWAITS! Break Mystery Crates [*] for Attack Shots [F]!");
                state->toastTimerMs = TOAST_DURATION_MS + 1500;
            } else {
                snprintf(state->toastMessage, sizeof(state->toastMessage),
                         "Level %d: %s (Password: %s)",
                         levelIndex, level_get_title(levelIndex),
                         level_get_password(levelIndex));
                state->toastTimerMs = TOAST_DURATION_MS;
            }
            return 1;
        }
    }
    return 0;
}

int level_verify_solvable(const GameState *state)
{
    int visited[BOARD_ROWS][BOARD_COLS];
    Position queue[BOARD_ROWS * BOARD_COLS];
    int head = 0, tail = 0;
    int birdsFound = 0;
    int birdsTotal = 0;
    int r, c;
    const int dr[4] = { -1, 1, 0, 0 };
    const int dc[4] = { 0, 0, -1, 1 };

    if (!state || state->snoopy.row < 0 || state->snoopy.row >= BOARD_ROWS ||
        state->snoopy.col < 0 || state->snoopy.col >= BOARD_COLS) {
        return 0;
    }

    memset(visited, 0, sizeof(visited));
    for (r = 0; r < BOARD_ROWS; r++) {
        for (c = 0; c < BOARD_COLS; c++) {
            if (state->board[r][c] == CELL_BIRD) {
                birdsTotal++;
            }
        }
    }

    if (birdsTotal == 0) {
        return 1;
    }

    visited[state->snoopy.row][state->snoopy.col] = 1;
    queue[tail++] = state->snoopy;

    while (head < tail) {
        Position cur = queue[head++];
        int curCell = state->board[cur.row][cur.col];
        int i;

        if (curCell == CELL_BIRD) {
            birdsFound++;
        }

        /* Account for teleporter warps in BFS reachability. */
        if (curCell == CELL_PORTAL_A || curCell == CELL_PORTAL_B) {
            int pr, pc;
            int target = (curCell == CELL_PORTAL_A) ? CELL_PORTAL_B : CELL_PORTAL_A;
            if (level_find_tile(state, target, &pr, &pc) && !visited[pr][pc]) {
                visited[pr][pc] = 1;
                queue[tail].row = pr;
                queue[tail].col = pc;
                tail++;
            }
        }

        for (i = 0; i < 4; i++) {
            int nr = cur.row + dr[i];
            int nc = cur.col + dc[i];
            if (nr >= 0 && nr < BOARD_ROWS && nc >= 0 && nc < BOARD_COLS &&
                !visited[nr][nc] &&
                is_bfs_passable(state->board[nr][nc], state->boss.active)) {
                visited[nr][nc] = 1;
                queue[tail].row = nr;
                queue[tail].col = nc;
                tail++;
            }
        }
    }

    return birdsFound == birdsTotal;
}

/**
 * @brief Carves a deterministic winding path from Snoopy toward a target cell
 *        so procedural seed levels always have structural corridors.
 * @param state     [IN/OUT] GameState providing RNG state.
 * @param carved    [IN/OUT] Boolean mask marking protected corridor cells.
 * @param start     [IN]     Starting coordinates.
 * @param target    [IN]     Destination coordinates.
 */
static void carve_corridor(GameState *state, int carved[BOARD_ROWS][BOARD_COLS],
                           Position start, Position target)
{
    int r = start.row;
    int c = start.col;

    carved[r][c] = 1;
    while (r != target.row || c != target.col) {
        int moveRow = (r != target.row);
        int moveCol = (c != target.col);

        if (moveRow && moveCol) {
            if ((level_next_rng(state) & 1u) == 0) {
                r += (target.row > r) ? 1 : -1;
            } else {
                c += (target.col > c) ? 1 : -1;
            }
        } else if (moveRow) {
            r += (target.row > r) ? 1 : -1;
        } else {
            c += (target.col > c) ? 1 : -1;
        }
        carved[r][c] = 1;
    }
}

int level_generate_from_seed(GameState *state, const char *seedInput)
{
    int carved[BOARD_ROWS][BOARD_COLS];
    Position birds[BIRDS_PER_LEVEL];
    char cleanSeed[MAX_SEED_LEN + 1];
    int r, c, i, ballsDesired;

    if (!state) {
        return 0;
    }

    reset_level_fields(state);
    state->levelIndex = 0;
    state->isSeedLevel = 1;

    /* Sanitize or synthesize an alphanumeric seed string. */
    if (!seedInput || seedInput[0] == '\0') {
        unsigned int raw = (unsigned int)GetTickCount64() ^ 0x5F3759DFu;
        const char charset[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
        for (i = 0; i < 8; i++) {
            raw = raw * 1664525u + 1013904223u;
            cleanSeed[i] = charset[raw % (sizeof(charset) - 1)];
        }
        cleanSeed[8] = '\0';
    } else {
        int idx = 0;
        for (i = 0; seedInput[i] != '\0' && idx < MAX_SEED_LEN; i++) {
            unsigned char ch = (unsigned char)seedInput[i];
            if (isalnum(ch) || ch == '-' || ch == '_') {
                cleanSeed[idx++] = (char)ch;
            }
        }
        if (idx == 0) {
            strcpy(cleanSeed, "SNOOPY");
        } else {
            cleanSeed[idx] = '\0';
        }
    }

    strcpy(state->seedString, cleanSeed);
    state->rngState = fnv1a_hash(cleanSeed);
    memset(carved, 0, sizeof(carved));

    /* Place Snoopy near center of arena. */
    state->snoopy.row = 4 + (int)(level_next_rng(state) % 2);
    state->snoopy.col = 9 + (int)(level_next_rng(state) % 2);

    /* Place 4 birds in the 4 quadrants. */
    birds[0].row = (int)(level_next_rng(state) % 2);
    birds[0].col = (int)(level_next_rng(state) % 3);
    birds[1].row = (int)(level_next_rng(state) % 2);
    birds[1].col = 17 + (int)(level_next_rng(state) % 3);
    birds[2].row = 8 + (int)(level_next_rng(state) % 2);
    birds[2].col = (int)(level_next_rng(state) % 3);
    birds[3].row = 8 + (int)(level_next_rng(state) % 2);
    birds[3].col = 17 + (int)(level_next_rng(state) % 3);

    /* Carve guaranteed solvable corridors first. */
    for (i = 0; i < BIRDS_PER_LEVEL; i++) {
        carve_corridor(state, carved, state->snoopy, birds[i]);
    }

    /* Populate terrain deterministically from the hashed PRNG. */
    for (r = 0; r < BOARD_ROWS; r++) {
        for (c = 0; c < BOARD_COLS; c++) {
            int distSnoopy = abs(r - state->snoopy.row) + abs(c - state->snoopy.col);
            unsigned int roll = level_next_rng(state) % 100;

            if (distSnoopy <= 1) {
                state->board[r][c] = CELL_EMPTY;
            } else if (carved[r][c]) {
                /* Keep carved corridors free of lethal traps or permanent walls. */
                if (roll < 18) {
                    state->board[r][c] = CELL_BREAKABLE;
                } else if (roll < 23) {
                    state->board[r][c] = CELL_BLINK;
                    state->blinkMask[r][c] = 1;
                } else {
                    state->board[r][c] = CELL_EMPTY;
                }
            } else {
                if (roll < 15) {
                    state->board[r][c] = CELL_WALL;
                } else if (roll < 29) {
                    state->board[r][c] = CELL_BREAKABLE;
                } else if (roll < 36) {
                    state->board[r][c] = CELL_TRAP;
                } else if (roll < 42) {
                    state->board[r][c] = CELL_BLINK;
                    state->blinkMask[r][c] = 1;
                } else if (roll < 46) {
                    state->board[r][c] = CELL_PUSH_ONCE;
                } else if (roll < 50) {
                    state->board[r][c] = CELL_PUSH_AUTO;
                } else if (roll < 53) {
                    state->board[r][c] = CELL_SURPRISE;
                } else {
                    state->board[r][c] = CELL_EMPTY;
                }
            }
        }
    }

    /* Stamp the 4 birds cleanly over their quadrant coordinates. */
    for (i = 0; i < BIRDS_PER_LEVEL; i++) {
        state->board[birds[i].row][birds[i].col] = CELL_BIRD;
        state->blinkMask[birds[i].row][birds[i].col] = 0;
    }
    state->birdsRemaining = BIRDS_PER_LEVEL;

    /* Place one linked teleporter pair and ensure both have open access. */
    {
        Position pA = { 2, 4 }, pB = { 7, 15 };
        if (state->board[pA.row][pA.col] != CELL_BIRD &&
            !(pA.row == state->snoopy.row && pA.col == state->snoopy.col) &&
            state->board[pB.row][pB.col] != CELL_BIRD &&
            !(pB.row == state->snoopy.row && pB.col == state->snoopy.col)) {
            state->board[pA.row][pA.col] = CELL_PORTAL_A;
            state->board[pB.row][pB.col] = CELL_PORTAL_B;
            state->blinkMask[pA.row][pA.col] = 0;
            state->blinkMask[pB.row][pB.col] = 0;
            if (state->board[2][5] != CELL_BIRD) {
                state->board[2][5] = CELL_EMPTY;
                state->blinkMask[2][5] = 0;
            }
            if (state->board[7][14] != CELL_BIRD) {
                state->board[7][14] = CELL_EMPTY;
                state->blinkMask[7][14] = 0;
            }
        }
    }

    /* Spawn 1 or 2 bouncing balls well away from Snoopy's spawn. */
    ballsDesired = 1 + (int)(level_next_rng(state) % 2);
    for (i = 0; i < ballsDesired; i++) {
        int br = (i == 0) ? 1 : 8;
        int bc = (i == 0) ? 5 : 14;
        if (abs(br - state->snoopy.row) + abs(bc - state->snoopy.col) < 5) {
            br = (br == 1) ? 0 : 9;
        }
        state->balls[state->ballCount].row = br;
        state->balls[state->ballCount].col = bc;
        state->balls[state->ballCount].dRow = (i == 0) ? 1 : -1;
        state->balls[state->ballCount].dCol = (i == 0) ? 1 : -1;
        state->balls[state->ballCount].active = 1;
        state->ballCount++;
    }

    /* Guarantee solvability via BFS; carve straight paths and re-verify. */
    if (!level_verify_solvable(state)) {
        for (i = 0; i < BIRDS_PER_LEVEL; i++) {
            int rCur = state->snoopy.row;
            int cCur = state->snoopy.col;
            while (rCur != birds[i].row || cCur != birds[i].col) {
                if (rCur != birds[i].row) {
                    rCur += (birds[i].row > rCur) ? 1 : -1;
                } else {
                    cCur += (birds[i].col > cCur) ? 1 : -1;
                }
                if (state->board[rCur][cCur] != CELL_BIRD &&
                    state->board[rCur][cCur] != CELL_PORTAL_A &&
                    state->board[rCur][cCur] != CELL_PORTAL_B) {
                    state->board[rCur][cCur] = CELL_EMPTY;
                    state->blinkMask[rCur][cCur] = 0;
                }
            }
        }
        if (!level_verify_solvable(state)) {
            return 0;
        }
    }

    snprintf(state->toastMessage, sizeof(state->toastMessage),
             "Seed [%s] generated (%d Ball%s) - BFS Verified!",
             state->seedString, state->ballCount,
             state->ballCount > 1 ? "s" : "");
    state->toastTimerMs = TOAST_DURATION_MS;
    return 1;
}
