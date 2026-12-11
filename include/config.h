/**
 * @file config.h
 * @brief Centralized configuration constants, display glyphs, colors, and
 *        tunable gameplay parameters for Snoopy's Revenge.
 *
 * Modifying values in this header lets developers easily adjust board size,
 * lives, timer duration, speeds, symbols, and colors without rewriting logic.
 */

#ifndef CONFIG_H
#define CONFIG_H

/* ============================================================================
 * Core Game & Board Dimensions (ECE ING3 Specification)
 * ============================================================================ */

/** Number of rows in a level grid (matrix height). */
#define BOARD_ROWS              10

/** Number of columns in a level grid (matrix width). */
#define BOARD_COLS              20

/** Number of handcrafted campaign levels (Levels 1-4 + Level 5 Boss Lair). */
#define CAMPAIGN_LEVEL_COUNT    5

/** Starting number of lives for a new game. */
#define INITIAL_LIVES           3

/** Maximum number of lives Snoopy can hold via extra-life pickups. */
#define MAX_LIVES               5

/** Time limit per level in seconds (120 seconds per specification). */
#define LEVEL_TIME_SEC          120

/** Time limit per level in milliseconds. */
#define LEVEL_TIME_MS           (LEVEL_TIME_SEC * 1000)

/** Number of birds (Woodstock & flock) required to clear a level. */
#define BIRDS_PER_LEVEL         4

/** Score points awarded per remaining second when completing a level. */
#define SCORE_PER_SECOND        100

/** Bonus points awarded by a Surprise Block score pickup. */
#define BONUS_SURPRISE_POINTS   500

/** Bonus points awarded for defeating The Red Baron on Level 5. */
#define BOSS_DEFEAT_BONUS       2000

/** Number of visual timer segments drawn around the arena perimeter. */
#define PERIMETER_SEGMENTS      60

/* ============================================================================
 * Entity Limits & String Capacities
 * ============================================================================ */

#define MAX_BALLS               2
#define MAX_MINIONS             3
#define MAX_PROJECTILES         4
#define MAX_TELEGRAPHS          32
#define MAX_SEED_LEN            24
#define MAX_NAME_LEN            24
#define MAX_PASSWORD_LEN        24
#define MAX_TOAST_LEN           80
#define MAX_HIGH_SCORES         10
#define MAX_PATH_LEN            260

/* ============================================================================
 * Real-Time Loop & Entity Timings (Milliseconds)
 * ============================================================================ */

#define FRAME_SLEEP_MS              30

/* Ball & blinking block intervals (Normal vs. Hardcore) */
#define BALL_INTERVAL_NORMAL_MS     270
#define BALL_INTERVAL_HARD_MS       195
#define BLINK_INTERVAL_NORMAL_MS    3000
#define BLINK_INTERVAL_HARD_MS      2100

/* Red Baron Boss parameters */
#define BOSS_MAX_HP                 4
#define BOSS_MOVE_P1_NORMAL_MS      650
#define BOSS_MOVE_P3_NORMAL_MS      440
#define BOSS_MOVE_P1_HARD_MS        480
#define BOSS_MOVE_P3_HARD_MS        330
#define BOSS_STUN_MS                1500
#define BOSS_FLASH_MS               450
#define BOSS_TELEGRAPH_MS           850
#define BOSS_DASH_COOLDOWN_MS       6000
#define BOSS_SUPPLY_RESPAWN_MS      14000

/* Minions & projectiles */
#define MINION_INTERVAL_NORMAL_MS   520
#define MINION_INTERVAL_HARD_MS     380
#define PROJECTILE_STEP_MS          70

/* Power-up & malus durations */
#define POWERUP_FREEZE_NORMAL_MS    6000
#define POWERUP_FREEZE_HARD_MS      4200
#define POWERUP_SHIELD_NORMAL_MS    6000
#define POWERUP_SHIELD_HARD_MS      4200
#define POWERUP_HASTE_MS            5000
#define MALUS_TIME_PENALTY_MS       5000
#define TOAST_DURATION_MS           3200

/* ============================================================================
 * Difficulty Multipliers & Key Bindings
 * ============================================================================ */

#define HARDCORE_SCORE_NUM          3
#define HARDCORE_SCORE_DEN          2   /* 1.5x score multiplier in Hardcore */

#define KEY_ESC                     27
#define KEY_SPACE                   ' '
#define KEY_BREAK_ALT               'e'
#define KEY_FIRE                    'f'
#define KEY_PAUSE                   'p'
#define KEY_MUTE                    'm'
#define KEY_SAVE_ALT                'k'
#define KEY_F5_SCAN                 63  /* Extended scan code after 0x00 */

/* ============================================================================
 * Console Double-Buffer Frame Dimensions (4x2 Sprites per Tile)
 * ============================================================================ */

#define TILE_W                      4
#define TILE_H                      2
#define RENDER_WIDTH                88
#define RENDER_HEIGHT               27
#define ARENA_OFFSET_X              2
#define ARENA_OFFSET_Y              3

/* Seed length limit enforced interactively in Seed Level Generator */
#define SEED_INPUT_MAX              8

/* ============================================================================
 * Windows Console Color Palette (Foreground Codes 0..15)
 * ============================================================================ */

#define COL_BLACK           0
#define COL_DARK_BLUE       1
#define COL_DARK_GREEN      2
#define COL_DARK_CYAN       3
#define COL_DARK_RED        4
#define COL_DARK_MAGENTA    5
#define COL_BROWN           6
#define COL_LIGHT_GRAY      7
#define COL_DARK_GRAY       8
#define COL_BLUE            9
#define COL_GREEN           10
#define COL_CYAN            11
#define COL_RED             12
#define COL_MAGENTA         13
#define COL_YELLOW          14
#define COL_WHITE           15

/* Semantic tile colors */
#define COL_TILE_EMPTY      COL_LIGHT_GRAY
#define COL_TILE_BREAKABLE  COL_BROWN
#define COL_TILE_SLIDING    COL_CYAN
#define COL_TILE_TRAP       COL_RED
#define COL_TILE_WALL       COL_DARK_GRAY
#define COL_TILE_BLINK      COL_MAGENTA
#define COL_TILE_PUSH_ONCE  COL_GREEN
#define COL_TILE_PUSH_LOCK  COL_DARK_GREEN
#define COL_TILE_SNOOPY     COL_WHITE
#define COL_TILE_SHIELDED   COL_YELLOW
#define COL_TILE_BALL       COL_BLUE
#define COL_TILE_BIRD       COL_YELLOW
#define COL_TILE_SURPRISE   COL_MAGENTA
#define COL_TILE_PORTAL     COL_CYAN
#define COL_TILE_BOSS       COL_RED
#define COL_TILE_BOSS_STUN  COL_YELLOW
#define COL_TILE_CAGE       COL_DARK_RED
#define COL_TILE_MINION     COL_LIGHT_GRAY
#define COL_TILE_PROJ       COL_YELLOW
#define COL_TILE_TELEGRAPH  COL_YELLOW

/* ============================================================================
 * Unicode / Code Page 850 Display Glyphs
 * ============================================================================ */

#define GLYPH_EMPTY         0x0020  /* ' ' */
#define GLYPH_BREAKABLE     0x2660  /* ♠ Breakable crate */
#define GLYPH_SLIDING       0x2192  /* → Auto-sliding block */
#define GLYPH_TRAP          0x2663  /* ♣ Trap hazard */
#define GLYPH_WALL          0x263C  /* ☼ Solid wall */
#define GLYPH_BLINK         0x25D9  /* ◙ Blinking block */
#define GLYPH_PUSH_ONCE     0x25AC  /* ▬ Push-once block */
#define GLYPH_PUSH_LOCKED   0x25A0  /* ■ Locked push-once block */
#define GLYPH_SNOOPY        0x263A  /* ☺ Snoopy */
#define GLYPH_BALL          0x2642  /* ♂ Bouncing ball */
#define GLYPH_BIRD          0x266B  /* ♫ Bird (Woodstock & flock) */
#define GLYPH_SURPRISE      0x2666  /* ♦ Surprise / Mystery crate */
#define GLYPH_PORTAL        0x25CE  /* ◎ Teleporter portal */
#define GLYPH_BOSS          L'R'    /* R The Red Baron */
#define GLYPH_CAGE          L'#'    /* # Boss corner barrier */
#define GLYPH_MINION        L'm'    /* m Scout Biplane minion */
#define GLYPH_PROJECTILE    0x2605  /* ★ Bark / Bone attack shot */
#define GLYPH_TELEGRAPH     L'!'    /* ! Boss attack telegraph */
#define GLYPH_HEART         0x2665  /* ♥ Life / HP icon */
#define GLYPH_TIMER_SEG     0x2588  /* █ Perimeter timer block */

/* ============================================================================
 * File Paths
 * ============================================================================ */

#define LEVELS_DIR          "levels"
#define SAVES_DIR           "saves"
#define SCORES_FILE         "scores.txt"

#endif /* CONFIG_H */
