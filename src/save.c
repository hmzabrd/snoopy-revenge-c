/**
 * @file save.c
 * @brief Implementation of validated text-format game save/load and sorted
 *        leaderboard persistence.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#ifdef _WIN32
#include <windows.h>
#endif
#include "save.h"

#define SAVE_MAGIC "SNOOPY_SAVE"

/**
 * @brief Case-insensitive ASCII comparison helper.
 * @param a [IN] First string.
 * @param b [IN] Second string.
 * @return 0 if equal ignoring ASCII case, non-zero otherwise.
 */
static int save_str_icmp(const char *a, const char *b)
{
    while (*a && *b) {
        int ca = tolower((unsigned char)*a);
        int cb = tolower((unsigned char)*b);
        if (ca != cb) {
            return ca - cb;
        }
        a++;
        b++;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

/**
 * @brief Checks whether a save slot name collides with Windows reserved device names.
 * @param name [IN] Candidate alphanumeric filename stem.
 * @return 1 if reserved (unsafe on Windows), 0 if safe.
 */
static int is_reserved_windows_name(const char *name)
{
    static const char * const reserved[] = {
        "CON", "PRN", "AUX", "NUL",
        "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
        "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"
    };
    int i;
    for (i = 0; i < (int)(sizeof(reserved) / sizeof(reserved[0])); i++) {
        if (save_str_icmp(name, reserved[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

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
 * @brief Validates a save slot name strictly ([A-Za-z0-9_-], non-reserved) and
 *        formats saves/<name>.sav.
 * @param rawName [IN]  User-supplied save slot name.
 * @param outPath [OUT] Safe formatted path (saves/<name>.sav).
 * @param outLen  [IN]  Size of outPath buffer.
 * @return 1 if valid and formatted without truncation, 0 otherwise.
 */
static int build_safe_save_path(const char *rawName, char *outPath, int outLen)
{
    int i, written;

    if (!rawName || rawName[0] == '\0' || !outPath || outLen <= 0) {
        return 0;
    }

    for (i = 0; rawName[i] != '\0'; i++) {
        unsigned char ch = (unsigned char)rawName[i];
        if (!isalnum(ch) && ch != '_' && ch != '-') {
            return 0;
        }
    }
    if (i > 63 || is_reserved_windows_name(rawName)) {
        return 0;
    }

    written = snprintf(outPath, (size_t)outLen, "%s%s/%s.sav",
                       get_root_prefix(), SAVES_DIR, rawName);
    return (written > 0 && written < outLen);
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
    char dirPath[MAX_PATH_LEN];
    FILE *fp;
    int i;

    if (!state || !build_safe_save_path(saveName, path, sizeof(path))) {
        return 0;
    }

#ifdef _WIN32
    if (snprintf(dirPath, sizeof(dirPath), "%s%s", get_root_prefix(), SAVES_DIR) > 0) {
        CreateDirectoryA(dirPath, NULL);
    }
#else
    (void)dirPath;
#endif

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

    fprintf(fp, "%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n",
            state->boss.active, state->boss.row, state->boss.col,
            state->boss.hp, state->boss.maxHp, state->boss.phase,
            state->boss.stunTimerMs, state->boss.flashTimerMs,
            state->boss.moveAccumMs,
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

    for (i = 0; i < MAX_PROJECTILES; i++) {
        fprintf(fp, "%d %d %d %d %d\n",
                state->projectiles[i].row, state->projectiles[i].col,
                state->projectiles[i].dRow, state->projectiles[i].dCol,
                state->projectiles[i].active);
    }

    fprintf(fp, "%d\n", state->telegraphCount);
    for (i = 0; i < state->telegraphCount; i++) {
        fprintf(fp, "%d %d %d %d\n",
                state->telegraphs[i].row, state->telegraphs[i].col,
                state->telegraphs[i].timerMs, state->telegraphs[i].kind);
    }

    fprintf(fp, "%d %d %d %d\n",
            state->ballAccumMs, state->blinkAccumMs,
            state->minionAccumMs, state->projAccumMs);

    write_matrix(fp, state->board);
    write_matrix(fp, state->pushUsed);

    if (ferror(fp)) {
        fclose(fp);
        return 0;
    }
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
    int diffInt, facingInt, i, r, c;
    int callerMuted;
    int boardBirds = 0;

    if (!state || !build_safe_save_path(saveName, path, sizeof(path))) {
        return 0;
    }
    callerMuted = state->soundMuted;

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
        snprintf(tmp.seedString, sizeof(tmp.seedString), "%s", seedBuf);
    }

    if (fscanf(fp, "%d %d %d %d %d",
               &diffInt, &tmp.lives, &tmp.totalScore,
               &tmp.remainingMs, &tmp.birdsRemaining) != 5) {
        fclose(fp);
        return 0;
    }
    if (diffInt != DIFF_NORMAL && diffInt != DIFF_HARDCORE) {
        fclose(fp);
        return 0;
    }
    tmp.difficulty = (DifficultyMode)diffInt;

    if (fscanf(fp, "%d %d %d", &tmp.snoopy.row, &tmp.snoopy.col, &facingInt) != 3) {
        fclose(fp);
        return 0;
    }
    if (facingInt < DIR_UP || facingInt > DIR_LEFT) {
        fclose(fp);
        return 0;
    }
    tmp.facing = (Direction)facingInt;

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
        if (b->row < 0 || b->row >= BOARD_ROWS ||
            b->col < 0 || b->col >= BOARD_COLS ||
            (b->dRow != -1 && b->dRow != 1) ||
            (b->dCol != -1 && b->dCol != 1) ||
            (b->active != 0 && b->active != 1)) {
            fclose(fp);
            return 0;
        }
    }

    if (fscanf(fp, "%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d",
               &tmp.boss.active, &tmp.boss.row, &tmp.boss.col,
               &tmp.boss.hp, &tmp.boss.maxHp, &tmp.boss.phase,
               &tmp.boss.stunTimerMs, &tmp.boss.flashTimerMs,
               &tmp.boss.moveAccumMs,
               &tmp.boss.dashCooldownMs, &tmp.boss.dashTelegraphMs,
               &tmp.boss.dashDirRow, &tmp.boss.dashDirCol,
               &tmp.boss.supplyAccumMs, &tmp.boss.phase2Triggered,
               &tmp.boss.phase3Triggered) != 16) {
        fclose(fp);
        return 0;
    }
    if (tmp.boss.active != 0 && tmp.boss.active != 1) {
        fclose(fp);
        return 0;
    }
    if (tmp.boss.active) {
        int dashManhattan = abs(tmp.boss.dashDirRow) + abs(tmp.boss.dashDirCol);
        if (tmp.boss.row < 0 || tmp.boss.row >= BOARD_ROWS ||
            tmp.boss.col < 0 || tmp.boss.col >= BOARD_COLS ||
            tmp.boss.maxHp < 1 || tmp.boss.maxHp > BOSS_MAX_HP ||
            tmp.boss.hp < 1 || tmp.boss.hp > tmp.boss.maxHp ||
            tmp.boss.phase < 1 || tmp.boss.phase > 3 ||
            tmp.boss.stunTimerMs < 0 || tmp.boss.stunTimerMs > 10000 ||
            tmp.boss.flashTimerMs < 0 || tmp.boss.flashTimerMs > 10000 ||
            tmp.boss.moveAccumMs < 0 || tmp.boss.moveAccumMs > 10000 ||
            tmp.boss.dashCooldownMs < 0 || tmp.boss.dashCooldownMs > 20000 ||
            tmp.boss.dashTelegraphMs < 0 || tmp.boss.dashTelegraphMs > 10000 ||
            (tmp.boss.dashTelegraphMs > 0 && dashManhattan != 1) ||
            tmp.boss.supplyAccumMs < 0 || tmp.boss.supplyAccumMs > 30000 ||
            tmp.boss.dashDirRow < -1 || tmp.boss.dashDirRow > 1 ||
            tmp.boss.dashDirCol < -1 || tmp.boss.dashDirCol > 1 ||
            (tmp.boss.phase2Triggered != 0 && tmp.boss.phase2Triggered != 1) ||
            (tmp.boss.phase3Triggered != 0 && tmp.boss.phase3Triggered != 1)) {
            fclose(fp);
            return 0;
        }
    }

    if (fscanf(fp, "%d", &tmp.minionCount) != 1 ||
        tmp.minionCount < 0 || tmp.minionCount > MAX_MINIONS) {
        fclose(fp);
        return 0;
    }
    for (i = 0; i < tmp.minionCount; i++) {
        Minion *m = &tmp.minions[i];
        int manhattan;
        if (fscanf(fp, "%d %d %d %d %d",
                   &m->row, &m->col, &m->dRow, &m->dCol, &m->active) != 5) {
            fclose(fp);
            return 0;
        }
        manhattan = abs(m->dRow) + abs(m->dCol);
        if (m->row < 0 || m->row >= BOARD_ROWS ||
            m->col < 0 || m->col >= BOARD_COLS ||
            (m->active != 0 && m->active != 1) ||
            (m->active && manhattan != 1)) {
            fclose(fp);
            return 0;
        }
    }

    for (i = 0; i < MAX_PROJECTILES; i++) {
        Projectile *p = &tmp.projectiles[i];
        int manhattan;
        if (fscanf(fp, "%d %d %d %d %d",
                   &p->row, &p->col, &p->dRow, &p->dCol, &p->active) != 5) {
            fclose(fp);
            return 0;
        }
        manhattan = abs(p->dRow) + abs(p->dCol);
        if ((p->active != 0 && p->active != 1) ||
            (p->active && (p->row < 0 || p->row >= BOARD_ROWS ||
                           p->col < 0 || p->col >= BOARD_COLS ||
                           manhattan != 1))) {
            fclose(fp);
            return 0;
        }
    }

    if (fscanf(fp, "%d", &tmp.telegraphCount) != 1 ||
        tmp.telegraphCount < 0 || tmp.telegraphCount > MAX_TELEGRAPHS) {
        fclose(fp);
        return 0;
    }
    for (i = 0; i < tmp.telegraphCount; i++) {
        TelegraphCell *tc = &tmp.telegraphs[i];
        if (fscanf(fp, "%d %d %d %d",
                   &tc->row, &tc->col, &tc->timerMs, &tc->kind) != 4) {
            fclose(fp);
            return 0;
        }
        if (tc->row < 0 || tc->row >= BOARD_ROWS ||
            tc->col < 0 || tc->col >= BOARD_COLS ||
            tc->timerMs < 1 || tc->timerMs > 10000 ||
            (tc->kind != 0 && tc->kind != 1)) {
            fclose(fp);
            return 0;
        }
    }

    if (fscanf(fp, "%d %d %d %d",
               &tmp.ballAccumMs, &tmp.blinkAccumMs,
               &tmp.minionAccumMs, &tmp.projAccumMs) != 4 ||
        tmp.ballAccumMs < 0 || tmp.ballAccumMs > 30000 ||
        tmp.blinkAccumMs < 0 || tmp.blinkAccumMs > 30000 ||
        tmp.minionAccumMs < 0 || tmp.minionAccumMs > 30000 ||
        tmp.projAccumMs < 0 || tmp.projAccumMs > 30000) {
        fclose(fp);
        return 0;
    }

    if (!read_matrix(fp, tmp.board, CELL_EMPTY, CELL_BOSS_CAGE) ||
        !read_matrix(fp, tmp.pushUsed, 0, 1)) {
        fclose(fp);
        return 0;
    }
    fclose(fp);

    /* Validate board consistency & scalar ranges. */
    for (r = 0; r < BOARD_ROWS; r++) {
        for (c = 0; c < BOARD_COLS; c++) {
            int cell = tmp.board[r][c];
            if (cell == CELL_SNOOPY || cell == CELL_BALL || cell == CELL_BOSS) {
                return 0;
            }
            if (cell == CELL_BIRD) {
                boardBirds++;
            }
        }
    }

    if (tmp.lives < 1 || tmp.lives > MAX_LIVES ||
        tmp.totalScore < 0 ||
        tmp.remainingMs <= 0 || tmp.remainingMs > LEVEL_TIME_MS ||
        tmp.levelIndex < 0 || tmp.levelIndex > CAMPAIGN_LEVEL_COUNT ||
        (tmp.isSeedLevel != 0 && tmp.isSeedLevel != 1) ||
        tmp.snoopy.row < 0 || tmp.snoopy.row >= BOARD_ROWS ||
        tmp.snoopy.col < 0 || tmp.snoopy.col >= BOARD_COLS ||
        tmp.attackCharges < 0 || tmp.attackCharges > 99 ||
        tmp.freezeTimerMs < 0 || tmp.freezeTimerMs > 30000 ||
        tmp.shieldTimerMs < 0 || tmp.shieldTimerMs > 30000 ||
        tmp.hasteTimerMs < 0 || tmp.hasteTimerMs > 30000 ||
        (tmp.blinkVisible != 0 && tmp.blinkVisible != 1) ||
        boardBirds < 1 || boardBirds > BIRDS_PER_LEVEL ||
        tmp.birdsRemaining != boardBirds) {
        return 0;
    }

    tmp.soundMuted = callerMuted;
    *state = tmp;
    snprintf(state->toastMessage, sizeof(state->toastMessage),
             "Saved game loaded! Resuming...");
    state->toastTimerMs = TOAST_DURATION_MS;
    return 1;
}

void save_add_score(const char *playerName, int score, DifficultyMode difficulty)
{
    char clean[MAX_NAME_LEN + 1];
    char scoresPath[MAX_PATH_LEN];
    FILE *fp;
    int i, idx = 0;

    if (!playerName || playerName[0] == '\0') {
        strcpy(clean, "AAA");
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
            strcpy(clean, "AAA");
        }
    }

    if (score < 0) {
        score = 0;
    }

    if (snprintf(scoresPath, sizeof(scoresPath), "%s%s",
                 get_root_prefix(), SCORES_FILE) <= 0) {
        return;
    }
    fp = fopen(scoresPath, "a");
    if (!fp) {
        return;
    }
    fprintf(fp, "%s %d %d\n", clean, score, (int)difficulty);
    (void)ferror(fp);
    fclose(fp);
}

int save_load_top_scores(ScoreEntry *outEntries, int maxEntries)
{
    char scoresPath[MAX_PATH_LEN];
    char line[128];
    FILE *fp;
    int count = 0;

    if (!outEntries || maxEntries <= 0) {
        return 0;
    }

    if (snprintf(scoresPath, sizeof(scoresPath), "%s%s",
                 get_root_prefix(), SCORES_FILE) <= 0) {
        return 0;
    }
    fp = fopen(scoresPath, "r");
    if (!fp) {
        return 0;
    }

    /* Stream line-by-line keeping only the top maxEntries without arbitrary cutoff. */
    while (fgets(line, sizeof(line), fp) != NULL) {
        ScoreEntry entry;
        int diffInt;
        if (sscanf(line, "%24s %d %d",
                   entry.playerName, &entry.score, &diffInt) != 3) {
            continue;
        }
        entry.difficulty = (diffInt == DIFF_HARDCORE) ? DIFF_HARDCORE : DIFF_NORMAL;

        if (count < maxEntries) {
            int pos = count++;
            while (pos > 0 && outEntries[pos - 1].score < entry.score) {
                outEntries[pos] = outEntries[pos - 1];
                pos--;
            }
            outEntries[pos] = entry;
        } else if (entry.score > outEntries[maxEntries - 1].score) {
            int pos = maxEntries - 1;
            while (pos > 0 && outEntries[pos - 1].score < entry.score) {
                outEntries[pos] = outEntries[pos - 1];
                pos--;
            }
            outEntries[pos] = entry;
        }
    }
    fclose(fp);
    return count;
}
