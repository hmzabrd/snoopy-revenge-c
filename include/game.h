/**
 * @file game.h
 * @brief Core gameplay engine interface: Snoopy actions, block physics,
 *        ball/minion/boss simulation, scoring, and interactive level loop.
 */

#ifndef GAME_H
#define GAME_H

#include "types.h"

/**
 * @brief Moves Snoopy 1 orthogonal cell in the given direction, handling
 *        collisions, traps, sliding blocks, push-once blocks, birds, and portals.
 * @param state [IN/OUT] Active GameState to update.
 * @param dir   [IN]     Target orthogonal direction.
 * @return 1 if the action succeeded (Snoopy moved, pushed a block, crushed Boss,
 *         or triggered a hazard/win), 0 if blocked or inactive.
 */
int game_move_snoopy(GameState *state, Direction dir);

/**
 * @brief Breaks a Breakable (1) or Surprise (10) block directly in front of
 *        Snoopy's current facing direction.
 * @param state [IN/OUT] Active GameState to update.
 * @return 1 if a block was broken, 0 otherwise.
 */
int game_break_adjacent(GameState *state);

/**
 * @brief Fires a straight-line Bark/Bone attack projectile in Snoopy's facing
 *        direction if at least 1 attack charge is available.
 * @param state [IN/OUT] Active GameState to update.
 * @return 1 if projectile was fired, 0 if no charges or slots available.
 */
int game_fire_projectile(GameState *state);

/**
 * @brief Steps all active diagonal bouncing balls by one grid diagonal,
 *        bouncing off borders and passing transparently through obstacles/portals.
 * @param state [IN/OUT] Active GameState to update.
 */
void game_update_balls(GameState *state);

/**
 * @brief Toggles the visibility/solidity state of all Blinking Blocks (5).
 * @param state [IN/OUT] Active GameState to update.
 */
void game_update_blink(GameState *state);

/**
 * @brief Advances the simulation by elapsedMs (timers, balls, blinking blocks,
 *        projectiles, minions, Red Baron boss AI, and collision checks).
 * @param state     [IN/OUT] Active GameState to advance.
 * @param elapsedMs [IN]     Milliseconds elapsed since previous frame.
 */
void game_tick(GameState *state, int elapsedMs);

/**
 * @brief Computes the level completion score bonus from remaining time and
 *        active difficulty mode.
 * @param state [IN] Completed GameState.
 * @return Integer points earned for clearing the level.
 */
int game_compute_level_score(const GameState *state);

/**
 * @brief Runs the interactive console game session starting from state until
 *        victory, Game Over, save-and-exit, or quit to main menu.
 * @param state [IN/OUT] Initialized GameState (loaded campaign, seed, or save).
 */
void game_run_session(GameState *state);

#endif /* GAME_H */
