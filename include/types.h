/**
 * @file types.h
 * @brief Core data types, enumerations, and game state structures for
 *        Snoopy's Revenge.
 */

#ifndef TYPES_H
#define TYPES_H

#include "config.h"

/**
 * @enum CellType
 * @brief Identifiers stored in level files (0-9 per PDF spec, 10-14 extensions).
 */
typedef enum {
    CELL_EMPTY      = 0,  /**< Walkable empty tile */
    CELL_BREAKABLE  = 1,  /**< Breakable block smashed by Space */
    CELL_PUSH_AUTO  = 2,  /**< Sliding block (slides in push direction) */
    CELL_TRAP       = 3,  /**< Deadly trap on contact */
    CELL_WALL       = 4,  /**< Indestructible obstacle */
    CELL_BLINK      = 5,  /**< Disappearing / reappearing periodic block */
    CELL_PUSH_ONCE  = 6,  /**< Single-use pushable block */
    CELL_SNOOPY     = 7,  /**< Snoopy spawn marker inside level file */
    CELL_BALL       = 8,  /**< Ball spawn marker inside level file */
    CELL_BIRD       = 9,  /**< Bird (Woodstock & flock) goal item */
    CELL_SURPRISE   = 10, /**< Mystery crate granting power-up or malus */
    CELL_PORTAL_A   = 11, /**< Teleporter Portal A (links to Portal B) */
    CELL_PORTAL_B   = 12, /**< Teleporter Portal B (links to Portal A) */
    CELL_BOSS       = 13, /**< Red Baron Boss spawn marker in level file */
    CELL_BOSS_CAGE  = 14  /**< Corner barrier unlocked when Boss hits 0 HP */
} CellType;

/**
 * @enum Direction
 * @brief Orthogonal cardinal directions for Snoopy movement and facing.
 */
typedef enum {
    DIR_UP    = 0,
    DIR_RIGHT = 1,
    DIR_DOWN  = 2,
    DIR_LEFT  = 3
} Direction;

/**
 * @enum DifficultyMode
 * @brief Selectable game difficulty altering speeds, durations, and scoring.
 */
typedef enum {
    DIFF_NORMAL   = 0,
    DIFF_HARDCORE = 1
} DifficultyMode;

/**
 * @enum InputAction
 * @brief Normalized non-blocking player actions parsed from keyboard input.
 */
typedef enum {
    ACT_NONE = 0,
    ACT_UP,
    ACT_DOWN,
    ACT_LEFT,
    ACT_RIGHT,
    ACT_BREAK,
    ACT_FIRE,
    ACT_PAUSE,
    ACT_MUTE,
    ACT_SAVE,
    ACT_QUIT
} InputAction;

/**
 * @struct Position
 * @brief Discrete 2D grid coordinates on the 10x20 board.
 */
typedef struct {
    int row; /**< Row index [0 .. BOARD_ROWS - 1] */
    int col; /**< Column index [0 .. BOARD_COLS - 1] */
} Position;

/**
 * @struct Ball
 * @brief Diagonal bouncing ball entity that passes transparently over tiles.
 */
typedef struct {
    int row;    /**< Current grid row */
    int col;    /**< Current grid column */
    int dRow;   /**< Vertical step (-1 or +1) */
    int dCol;   /**< Horizontal step (-1 or +1) */
    int active; /**< 1 if active, 0 if unused */
} Ball;

/**
 * @struct Projectile
 * @brief Straight-line player Bark/Bone attack projectile in the Boss level.
 */
typedef struct {
    int row;    /**< Current grid row */
    int col;    /**< Current grid column */
    int dRow;   /**< Row velocity (-1, 0, or +1) */
    int dCol;   /**< Column velocity (-1, 0, or +1) */
    int active; /**< 1 if flying, 0 if inactive */
} Projectile;

/**
 * @struct Minion
 * @brief Scout Biplane helper summoned by The Red Baron in Phase 3.
 */
typedef struct {
    int row;    /**< Current grid row */
    int col;    /**< Current grid column */
    int dRow;   /**< Patrol row step */
    int dCol;   /**< Patrol column step */
    int active; /**< 1 if active on board, 0 otherwise */
} Minion;

/**
 * @struct TelegraphCell
 * @brief Flashing warning marker shown before Boss special attacks land.
 */
typedef struct {
    int row;     /**< Target grid row */
    int col;     /**< Target grid column */
    int timerMs; /**< Remaining warning duration in ms */
    int kind;    /**< 0 = Dash attack zone, 1 = Trap/Blink drop warning */
} TelegraphCell;

/**
 * @struct BossState
 * @brief State machine for Level 5 Final Boss (The Red Baron).
 */
typedef struct {
    int active;           /**< 1 if Boss is currently alive in level */
    int row;              /**< Current grid row */
    int col;              /**< Current grid column */
    int hp;               /**< Current health points (starts at BOSS_MAX_HP) */
    int maxHp;            /**< Maximum health points */
    int phase;            /**< Escalation phase: 1 (4-3 HP), 2 (2 HP), 3 (1 HP) */
    int stunTimerMs;      /**< Remaining stun duration after taking a hit */
    int flashTimerMs;     /**< Visual hit-flash timer */
    int moveAccumMs;      /**< Movement interval accumulator */
    int dashCooldownMs;   /**< Time until next telegraphed dash in Phase 3 */
    int dashTelegraphMs;  /**< Active dash telegraph countdown */
    int dashDirRow;       /**< Pending dash row direction */
    int dashDirCol;       /**< Pending dash col direction */
    int supplyAccumMs;    /**< Supply/ammo crate respawn accumulator */
    int phase2Triggered;  /**< 1 once Phase 2 reinforcement wave spawned */
    int phase3Triggered;  /**< 1 once Phase 3 reinforcement wave spawned */
} BossState;

/**
 * @struct GameState
 * @brief Complete runtime state of an active game session (serializable).
 */
typedef struct {
    int board[BOARD_ROWS][BOARD_COLS];     /**< Terrain cell IDs */
    int blinkMask[BOARD_ROWS][BOARD_COLS]; /**< Legacy/reserved mask for SNOOPY_SAVE_V1 .sav compatibility */
    int blinkVisible;                      /**< 1 when blinking walls are solid */
    int pushUsed[BOARD_ROWS][BOARD_COLS];  /**< 1 when CELL_PUSH_ONCE is locked */

    Position snoopy;                       /**< Snoopy's current coordinates */
    Direction facing;                      /**< Snoopy's facing direction */

    Ball balls[MAX_BALLS];                 /**< Active bouncing balls */
    int ballCount;                         /**< Count of active balls [0..MAX_BALLS] */

    BossState boss;                        /**< Final boss state (Level 5) */
    Minion minions[MAX_MINIONS];           /**< Boss-summoned helper enemies */
    int minionCount;                       /**< Count of active minions */
    Projectile projectiles[MAX_PROJECTILES]; /**< Player attack projectiles */
    TelegraphCell telegraphs[MAX_TELEGRAPHS]; /**< Active boss attack warnings */
    int telegraphCount;                    /**< Number of active telegraphs */

    int levelIndex;                        /**< 1..CAMPAIGN_LEVEL_COUNT, or 0 for Seed */
    int isSeedLevel;                       /**< 1 if generated from an alphanumeric seed */
    char seedString[MAX_SEED_LEN + 1];     /**< Seed text used when isSeedLevel == 1 */
    DifficultyMode difficulty;             /**< Normal or Hardcore mode */

    int lives;                             /**< Remaining lives */
    int totalScore;                        /**< Cumulative score across levels */
    int remainingMs;                       /**< Remaining level timer in ms */
    int birdsRemaining;                    /**< Uncollected birds left on board */

    int attackCharges;                     /**< Boss attack shots available */
    int freezeTimerMs;                     /**< Remaining Freeze Clock duration */
    int shieldTimerMs;                     /**< Remaining Invincibility Shield duration */
    int hasteTimerMs;                      /**< Remaining Malus ball-haste duration */

    int paused;                            /**< 1 when paused */
    int levelWon;                          /**< 1 when all 4 birds collected */
    int playerDead;                        /**< 1 when Snoopy lost a life this tick */
    int quitToMenu;                        /**< 1 when player chose to exit to menu */

    char deathReason[64];                  /**< Message explaining why Snoopy lost a life */
    char toastMessage[MAX_TOAST_LEN];      /**< Live event banner below the arena */
    int toastTimerMs;                      /**< Remaining duration for toast banner */

    int ballAccumMs;                       /**< Ball update interval accumulator */
    int blinkAccumMs;                      /**< Blink toggle accumulator */
    int minionAccumMs;                     /**< Minion step accumulator */
    int projAccumMs;                       /**< Projectile step accumulator */
    int soundMuted;                        /**< 1 when audio cues are muted */
    unsigned int rngState;                 /**< Deterministic xorshift32 state */
} GameState;

/**
 * @struct ScoreEntry
 * @brief One leaderboard record persisted in scores.txt.
 */
typedef struct {
    char playerName[MAX_NAME_LEN + 1]; /**< Player handle (no spaces) */
    int score;                         /**< Total score achieved */
    DifficultyMode difficulty;         /**< Difficulty mode played */
} ScoreEntry;

#endif /* TYPES_H */
