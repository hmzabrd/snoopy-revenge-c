/**
 * @file level.h
 * @brief Level loading from text files, campaign password registry,
 *        solvability verification (BFS), and Minecraft-style procedural seed
 *        generation for Snoopy's Revenge.
 */

#ifndef LEVEL_H
#define LEVEL_H

#include "types.h"

/**
 * @brief Returns the secret access password for a campaign level.
 * @param levelIndex [IN] 1-based campaign level number [1..CAMPAIGN_LEVEL_COUNT].
 * @return Read-only password string, or NULL if levelIndex is invalid.
 */
const char *level_get_password(int levelIndex);

/**
 * @brief Returns the human-readable title of a campaign level.
 * @param levelIndex [IN] 1-based campaign level number [1..CAMPAIGN_LEVEL_COUNT].
 * @return Read-only title string, "Procedural Seed Level" for level 0,
 *         or "Unknown" if levelIndex is out of range.
 */
const char *level_get_title(int levelIndex);

/**
 * @brief Looks up a campaign level index matching the provided password.
 * @param password [IN] Candidate password string (case-insensitive check).
 * @return 1-based level index on match, or 0 if password is unknown.
 */
int level_find_by_password(const char *password);

/**
 * @brief Loads and validates a 10x20 level grid from an explicit text file path.
 *        Preserves caller's difficulty, lives, totalScore, and soundMuted fields
 *        while resetting level-local timers, entities, and masks.
 * @param state    [IN/OUT] GameState populated with parsed board and entities.
 * @param filepath [IN]     Path to the .txt level grid file.
 * @param errMsg   [OUT]    Optional buffer receiving validation failure details (or NULL).
 * @param errLen   [IN]     Size of errMsg buffer in bytes.
 * @return 1 on success, 0 on I/O or validation error.
 */
int level_load_from_file(GameState *state, const char *filepath,
                         char *errMsg, int errLen);

/**
 * @brief Loads a numbered campaign level (from levels/levelN.txt or ../levels/levelN.txt).
 * @param state      [IN/OUT] GameState initialized for the requested campaign level.
 * @param levelIndex [IN]     1-based level number [1..CAMPAIGN_LEVEL_COUNT].
 * @return 1 on success, 0 if file missing or invalid.
 */
int level_load_campaign(GameState *state, int levelIndex);

/**
 * @brief Deterministically generates a guaranteed-solvable 10x20 level from an
 *        alphanumeric seed string (FNV-1a hash + xorshift32 PRNG + BFS verifier).
 *        If seedInput is NULL or empty, a random 8-character seed is created.
 * @param state     [IN/OUT] GameState populated with the generated level.
 * @param seedInput [IN]     Seed string (letters/digits), or empty for random.
 * @return 1 on success.
 */
int level_generate_from_seed(GameState *state, const char *seedInput);

/**
 * @brief Verifies via Breadth-First Search (BFS) that Snoopy can reach all
 *        4 birds from his starting cell (accounting for teleporters and cages).
 * @param state [IN] GameState whose board and Snoopy spawn are checked.
 * @return 1 if all 4 birds (or fewer if partially collected) are reachable, 0 otherwise.
 */
int level_verify_solvable(const GameState *state);

/**
 * @brief Advances the deterministic xorshift32 PRNG stored in GameState.
 * @param state [IN/OUT] GameState whose rngState is stepped.
 * @return Pseudo-random unsigned 32-bit value.
 */
unsigned int level_next_rng(GameState *state);

/**
 * @brief Finds the first grid coordinates matching cellType on the board.
 * @param state    [IN]  GameState to search.
 * @param cellType [IN]  Target CellType ID.
 * @param outRow   [OUT] Row index if found.
 * @param outCol   [OUT] Column index if found.
 * @return 1 if found, 0 otherwise.
 */
int level_find_tile(const GameState *state, int cellType, int *outRow, int *outCol);

#endif /* LEVEL_H */
