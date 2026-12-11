/**
 * @file save.c
 * @brief Implementation of validated text-format game save/load and sorted
 *        leaderboard persistence.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "save.h"

#define SAVE_MAGIC "SNOOPY_SAVE_V1"

/**
 * @brief Returns "../" if executable was launched inside bin/ instead of repo root.
 * @return Prefix string ("" or "../").
 */
static const char *get_root_prefix(void)
{
    FILE *probe = fopen(LEVELS_DIR "/level1.txt", "r");
    if (probe) {
        fclose(probe);
        return "";
    }
    probe = fopen("../" LEVELS_DIR "/level1.txt", "r");
    if (probe) {
        fclose(probe);
        return "../";
    }
    return "";
}

/**
 * @brief Sanitizes a player-supplied filename into a safe path under saves/.
 * @param rawName [IN]  User-supplied save slot name.
 * @param outPath [OUT] Safe formatted path (saves/<name>.sav).
 * @param outLen  [IN]  Size of outPath buffer.
 * @return 1 if resulting name is non-empty, 0 otherwise.
 */
static int build_safe_save_path(const char *rawName, char *outPath, int outLen)
{
    char clean[64];
    int i, idx = 0;

    if (!rawName || rawName[0] == '\0') {
        return 0;
    }

    for (i = 0; rawName[i] != '\0' && idx < (int)sizeof(clean) - 1; i++) {
        unsigned char ch = (unsigned char)rawName[i];
        if (isalnum(ch) || ch == '_' || ch == '-') {
            clean[idx++] = (char)ch;
        }
    }
    clean[idx] = '\0';

    if (idx == 0) {
        return 0;
    }

    snprintf(outPath, (size_t)outLen, "%s%s/%s.sav",
             get_root_prefix(), SAVES_DIR, clean);
    return 1;
}

/**
 * @brief Writes a 10x20 integer matrix to a save file stream.
 * @param fp     [IN/OUT] Open writable file stream.
 * @param matrix [IN]     10x20 integer grid to serialize.
 */
static void write_matrix(FILE *fp, const int matrix[BOARD_ROWS][BOARD_COLS])
{
    int r, c;
    for (r = 0; r < BOARD_ROWS; r++) {
        for (c = 0; c < BOARD_COLS; c++) {
            fprintf(fp, "%d%c", matrix[r][c], (c == BOARD_COLS - 1) ? '\n' : ' ');
        }
    }
}

/**
 * @brief Reads and range-checks a 10x20 integer matrix from a save stream.
 * @param fp     [IN/OUT] Open readable file stream.
 * @param matrix [OUT]    Destination 10x20 matrix.
 * @param minVal [IN]     Minimum allowed integer value.
 * @param maxVal [IN]     Maximum allowed integer value.
 * @return 1 on success, 0 on parse or range error.
 */
static int read_matrix(FILE *fp, int matrix[BOARD_ROWS][BOARD_COLS],
                       int minVal, int maxVal)
{
    int r, c, val;
    for (r = 0; r < BOARD_ROWS; r++) {
        for (c = 0; c < BOARD_COLS; c++) {
            if (fscanf(fp, "%d", &val) != 1 || val < minVal || val > maxVal) {
                return 0;
            }
            matrix[r][c] = val;
        }
    }
    return 1;
}

int save_write_game(const GameState *state, const char *saveName)
{
    char path[MAX_PATH_LEN];
    FILE *fp;
    int i;

    if (!state || !build_safe_save_path(saveName, path, sizeof(path))) {
        return 0;
    }

    fp = fopen(path, "w");
    if (!fp) {
        return 0;
    }

    fprintf(fp, "%s\n", SAVE_MAGIC);
    fprintf(fp, "%d %d %s\n",
            state->levelIndex, state->isSeedLevel,
            (state->seedString[0] != '\0') ? state->seedString : "NONE");
    fprintf(fp, "%d %d %d %d %d\n",
            (int)state->difficulty, state->lives, state->totalScore,
            state->remainingMs, state->birdsRemaining);
    fprintf(fp, "%d %d %d\n",
            state->snoopy.row, state->snoopy.col, (int)state->facing);
    fprintf(fp, "%d %d %d %d %d %u\n",
            state->attackCharges, state->freezeTimerMs, state->shieldTimerMs,
            state->hasteTimerMs, state->blinkVisible, state->rngState);

    fprintf(fp, "%d\n", state->ballCount);
    for (i = 0; i < state->ballCount; i++) {
        fprintf(fp, "%d %d %d %d %d\n",
                state->balls[i].row, state->balls[i].col,
                state->balls[i].dRow, state->balls[i].dCol,
                state->balls[i].active);
    }

    fprintf(fp, "%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n",
            state->boss.active, state->boss.row, state->boss.col,
            state->boss.hp, state->boss.maxHp, state->boss.phase,
            state->boss.stunTimerMs, state->boss.flashTimerMs,
            state->boss.dashCooldownMs, state->boss.dashTelegraphMs,
            state->boss.dashDirRow, state->boss.dashDirCol,
            state->boss.supplyAccumMs, state->boss.phase2Triggered,
            state->boss.phase3Triggered);

    fprintf(fp, "%d\n", state->minionCount);
    for (i = 0; i < state->minionCount; i++) {
        fprintf(fp, "%d %d %d %d %d\n",
                state->minions[i].row, state->minions[i].col,
                state->minions[i].dRow, state->minions[i].dCol,
                state->minions[i].active);
    }

    write_matrix(fp, state->board);
    write_matrix(fp, state->blinkMask);
    write_matrix(fp, state->pushUsed);

    if (fclose(fp) != 0) {
        return 0;
    }
    return 1;
}

int save_read_game(GameState *state, const char *saveName)
{
    char path[MAX_PATH_LEN];
    char magic[32];
    char seedBuf[MAX_SEED_LEN + 1];
    FILE *fp;
    GameState tmp;
    int diffInt, facingInt, i;

    if (!state || !build_safe_save_path(saveName, path, sizeof(path))) {
        return 0;
    }

    fp = fopen(path, "r");
    if (!fp) {
        return 0;
    }

    memset(&tmp, 0, sizeof(tmp));
    if (fscanf(fp, "%31s", magic) != 1 || strcmp(magic, SAVE_MAGIC) != 0) {
        fclose(fp);
        return 0;
    }

    if (fscanf(fp, "%d %d %24s", &tmp.levelIndex, &tmp.isSeedLevel, seedBuf) != 3) {
        fclose(fp);
        return 0;
    }
    if (strcmp(seedBuf, "NONE") != 0) {
        strcpy(tmp.seedString, seedBuf);
    }

    if (fscanf(fp, "%d %d %d %d %d",
               &diffInt, &tmp.lives, &tmp.totalScore,
               &tmp.remainingMs, &tmp.birdsRemaining) != 5) {
        fclose(fp);
        return 0;
    }
    tmp.difficulty = (diffInt == DIFF_HARDCORE) ? DIFF_HARDCORE : DIFF_NORMAL;

    if (fscanf(fp, "%d %d %d", &tmp.snoopy.row, &tmp.snoopy.col, &facingInt) != 3) {
        fclose(fp);
        return 0;
    }
    tmp.facing = (facingInt >= DIR_UP && facingInt <= DIR_LEFT)
                 ? (Direction)facingInt : DIR_RIGHT;

    if (fscanf(fp, "%d %d %d %d %d %u",
               &tmp.attackCharges, &tmp.freezeTimerMs, &tmp.shieldTimerMs,
               &tmp.hasteTimerMs, &tmp.blinkVisible, &tmp.rngState) != 6) {
        fclose(fp);
        return 0;
    }

    if (fscanf(fp, "%d", &tmp.ballCount) != 1 ||
        tmp.ballCount < 0 || tmp.ballCount > MAX_BALLS) {
        fclose(fp);
        return 0;
    }
    for (i = 0; i < tmp.ballCount; i++) {
        Ball *b = &tmp.balls[i];
        if (fscanf(fp, "%d %d %d %d %d",
                   &b->row, &b->col, &b->dRow, &b->dCol, &b->active) != 5) {
            fclose(fp);
            return 0;
        }
        if (b->row < 0 || b->row >= BOARD_ROWS || b->col < 0 || b->col >= BOARD_COLS) {
            fclose(fp);
            return 0;
        }
    }

    if (fscanf(fp, "%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d",
               &tmp.boss.active, &tmp.boss.row, &tmp.boss.col,
               &tmp.boss.hp, &tmp.boss.maxHp, &tmp.boss.phase,
               &tmp.boss.stunTimerMs, &tmp.boss.flashTimerMs,
               &tmp.boss.dashCooldownMs, &tmp.boss.dashTelegraphMs,
               &tmp.boss.dashDirRow, &tmp.boss.dashDirCol,
               &tmp.boss.supplyAccumMs, &tmp.boss.phase2Triggered,
               &tmp.boss.phase3Triggered) != 15) {
        fclose(fp);
        return 0;
    }

    if (fscanf(fp, "%d", &tmp.minionCount) != 1 ||
        tmp.minionCount < 0 || tmp.minionCount > MAX_MINIONS) {
        fclose(fp);
        return 0;
    }
    for (i = 0; i < tmp.minionCount; i++) {
        Minion *m = &tmp.minions[i];
        if (fscanf(fp, "%d %d %d %d %d",
                   &m->row, &m->col, &m->dRow, &m->dCol, &m->active) != 5) {
            fclose(fp);
            return 0;
        }
    }

    if (!read_matrix(fp, tmp.board, CELL_EMPTY, CELL_BOSS_CAGE) ||
        !read_matrix(fp, tmp.blinkMask, 0, 1) ||
        !read_matrix(fp, tmp.pushUsed, 0, 1)) {
        fclose(fp);
        return 0;
    }
    fclose(fp);

    /* Discard transient dash telegraph state not serialized in save file. */
    tmp.boss.dashTelegraphMs = 0;

    /* Validate core invariants. */
    if (tmp.lives < 1 || tmp.lives > MAX_LIVES ||
        tmp.remainingMs <= 0 || tmp.remainingMs > LEVEL_TIME_MS ||
        tmp.levelIndex < 0 || tmp.levelIndex > CAMPAIGN_LEVEL_COUNT ||
        tmp.snoopy.row < 0 || tmp.snoopy.row >= BOARD_ROWS ||
        tmp.snoopy.col < 0 || tmp.snoopy.col >= BOARD_COLS) {
        return 0;
    }

    *state = tmp;
    snprintf(state->toastMessage, sizeof(state->toastMessage),
             "Saved game loaded! Resuming...");
    state->toastTimerMs = TOAST_DURATION_MS;
    return 1;
}

void save_add_score(const char *playerName, int score, DifficultyMode difficulty)
{
    char clean[MAX_NAME_LEN + 1];
    FILE *fp;
    int i, idx = 0;

    if (!playerName || playerName[0] == '\0') {
        strcpy(clean, "Player");
    } else {
        for (i = 0; playerName[i] != '\0' && idx < MAX_NAME_LEN; i++) {
            unsigned char ch = (unsigned char)playerName[i];
            if (isspace(ch)) {
                clean[idx++] = '_';
            } else if (isprint(ch)) {
                clean[idx++] = (char)ch;
            }
        }
        clean[idx] = '\0';
        if (idx == 0) {
            strcpy(clean, "Player");
        }
    }

    {
        char scoresPath[MAX_PATH_LEN];
        snprintf(scoresPath, sizeof(scoresPath), "%s%s", get_root_prefix(), SCORES_FILE);
        fp = fopen(scoresPath, "a");
    }
    if (!fp) {
        return;
    }
    fprintf(fp, "%s %d %d\n", clean, score, (int)difficulty);
    fclose(fp);
}

int save_load_top_scores(ScoreEntry *outEntries, int maxEntries)
{
    ScoreEntry all[200];
    int count = 0;
    int diffInt;
    FILE *fp;
    int i, j;

    if (!outEntries || maxEntries <= 0) {
        return 0;
    }

    {
        char scoresPath[MAX_PATH_LEN];
        snprintf(scoresPath, sizeof(scoresPath), "%s%s", get_root_prefix(), SCORES_FILE);
        fp = fopen(scoresPath, "r");
    }
    if (!fp) {
        return 0;
    }

    while (count < 200 &&
           fscanf(fp, "%24s %d %d",
                  all[count].playerName, &all[count].score, &diffInt) == 3) {
        all[count].difficulty = (diffInt == DIFF_HARDCORE) ? DIFF_HARDCORE : DIFF_NORMAL;
        count++;
    }
    fclose(fp);

    /* Sort descending by score (insertion/selection sort). */
    for (i = 0; i < count - 1; i++) {
        int best = i;
        for (j = i + 1; j < count; j++) {
            if (all[j].score > all[best].score) {
                best = j;
            }
        }
        if (best != i) {
            ScoreEntry tmp = all[i];
            all[i] = all[best];
            all[best] = tmp;
        }
    }

    if (count > maxEntries) {
        count = maxEntries;
    }
    for (i = 0; i < count; i++) {
        outEntries[i] = all[i];
    }
    return count;
}
