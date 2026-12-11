/**
 * @file save.h
 * @brief Game state save/load serialization and high-score leaderboard persistence.
 */

#ifndef SAVE_H
#define SAVE_H

#include "types.h"

/**
 * @brief Saves the complete GameState to saves/<sanitized_name>.sav.
 * @param state    [IN] Read-only GameState to persist.
 * @param saveName [IN] Player-chosen save file name (without path traversal).
 * @return 1 on success, 0 on invalid name or I/O error.
 */
int save_write_game(const GameState *state, const char *saveName);

/**
 * @brief Loads and validates a saved GameState from saves/<sanitized_name>.sav.
 * @param state    [OUT] Destination GameState populated from disk.
 * @param saveName [IN]  Save file name entered by the player.
 * @return 1 on valid save loaded, 0 if missing, unreadable, or corrupt.
 */
int save_read_game(GameState *state, const char *saveName);

/**
 * @brief Appends a new player score entry to the persistent leaderboard file.
 * @param playerName [IN] Player name (spaces sanitized to underscores).
 * @param score      [IN] Total score achieved.
 * @param difficulty [IN] Difficulty mode used for this run.
 */
void save_add_score(const char *playerName, int score, DifficultyMode difficulty);

/**
 * @brief Loads and returns the top leaderboard scores sorted descending.
 * @param outEntries [OUT] Array receiving up to maxEntries sorted records.
 * @param maxEntries [IN]  Capacity of outEntries array.
 * @return Number of valid entries loaded [0..maxEntries].
 */
int save_load_top_scores(ScoreEntry *outEntries, int maxEntries);

#endif /* SAVE_H */
