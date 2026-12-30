/* game.h: all of the game's state. Its members are the original's variables, named by what they are; where the original's
 * numbering means something, it is kept (objects 1 to 500). */
#ifndef ISLE_GAME_GAME_H
#define ISLE_GAME_GAME_H

#include <stdbool.h>
#include <stdint.h>

#include "common/notice.h"
#include "common/pacer.h"
#include "isle/game/keys.h"
#include "isle/game/mouse.h"
#include "isle/game/sound.h"
#include "isle/game/texts.h"
#include "isle/render/assets.h"
#include "isle/render/colors.h"
#include "isle/render/images.h"
#include "isle/render/island.h"
#include "isle/render/render.h"

enum {
    DOLLAR = 64, /* money is counted in 64ths */
    YEAR = 64, /* turns */
    SIDES = 2,
    SIDE_SLOTS = 3, /* the last one is for an object of nobody: nothing reads it */
    LAST_ISLAND = 10,
    TURN_PERIOD = 24,
    MESSAGE_LINES = 4,
    MESSAGE_WIDTH = 25,
    NAME_SIZE = 17, /* a Pascal String[16]: the length, then the characters */
    SCORE_ENTRIES = 10,
    SCORE_NAME_SIZE = 13, /* a Pascal String[12] */
    FAVORITES = 4,
    MAX_AREAS = 20,
    UNUSED_BYTES = 9,

    /* places in the map's pictures */
    IMAGE_POINTER = 0, /* the second one: a unit is marked */
    IMAGE_FLAG = 17, /* one of each colour */
    IMAGE_HOME_1 = 34, /* the peasants' home at level 1, 2 and 0 */
    IMAGE_HOME_2 = 89,
    IMAGE_HOME = 85,
    IMAGE_CASTLE = 62, /* a castle is a tower with this picture */
    IMAGE_STATUE = 80,
    IMAGE_FOUNTAIN = 287
};

typedef enum island_result {
    RESULT_NONE, /* the island goes on */
    RESULT_QUIT,
    RESULT_WON,
    RESULT_LOST,
    RESULT_SKIPPED
} island_result_t;

typedef enum race {
    RACE_FIRST,
    RACE_TRAINED, /* its units start half trained */
    RACE_AGILE /* one shot in three misses it */
} race_t;

typedef enum dragon_state {
    DRAGON_RISING,
    DRAGON_FLYING,
    DRAGON_BEATEN,
    DRAGON_RESTING,
    DRAGON_THROWN,
    DRAGON_FIGHTING,
    DRAGON_SPITTING,
    DRAGON_WON
} dragon_state_t;

/* TPlayer */
typedef struct player {
    uint8_t color, level;
    int32_t money;
    int16_t income, spending; /* of this turn */
    int16_t mill_bonus;
    uint8_t race; /* race_t */
} player_t;

/* What the computer is up to. TPlan */
typedef struct plan {
    int16_t free_posts;
    int16_t next_attack; /* in turns */
    int16_t poor_until; /* a turn */
    int16_t spare1, spare2;
    bool builder_out;
    int8_t want_building, want_unit; /* object_kind_t, or 0 */
    int8_t favorites[FAVORITES];
} plan_t;

/* TSettings */
typedef struct settings {
    int16_t humanity;
    int16_t fights_won, fights_lost; /* of the dragons */
    int16_t level; /* which buildings are on offer */
    int16_t enemy_min_profit;
    int16_t island_years, game_years;
    int16_t enemy_bonus;
    int16_t difficulty;
    int16_t song1, song2;
    uint8_t people_flag[PEOPLE_COUNT]; /* of people 1 to 4 */
    uint8_t dragon_wait, dragon_parry; /* the computer's */
    int32_t score;
    uint8_t player_name[NAME_SIZE];
} settings_t;

/* TDragon */
typedef struct dragon {
    int16_t speed_x, speed_y, dir_x, dir_y, last_dir_x, last_dir_y;
    int16_t x, y, height;
    uint8_t trail[8]; /* the last directions, a ring */
    uint8_t trail_pos, phase, wait, counter;
    int8_t facing;
    uint8_t state; /* dragon_state_t */
} dragon_t;

typedef struct score {
    int32_t points;
    uint8_t name[SCORE_NAME_SIZE];
} score_t;

typedef struct score_table {
    score_t entries[SCORE_ENTRIES]; /* the best one first */
} score_table_t;

/* A rectangle that can be clicked, and the key it stands for. mou TArea */
typedef struct area {
    int16_t x, y, w, h;
    uint8_t key;
} area_t;

/* Where the game waits. */
typedef enum game_place {
    PLACE_SPEED,
    PLACE_TWO_TICKS,
    PLACE_TICK,
    PLACE_CHOICE
} game_place_t;

/* For the trace runner; all NULL in the real game. */
/* Not the original's: see modes.h. */
typedef struct modes {
    bool original;
    bool smooth; /* the rest is for the improved game only */
    bool fixes;
    unsigned fps; /* pictures a second of smooth motion */
} modes_t;

typedef struct map_place {
    int16_t x, y;
} map_place_t;

/* The pointer of the improved game between two turns: see pointer.h. */
typedef struct pointer_live {
    int32_t x2, y2; /* on the map, in half pixels */
    int16_t turn_x, turn_y; /* pointer_x and pointer_y when the wait began */
    bool active;
} pointer_live_t;

/* What the pictures show while the game waits. */
typedef enum motion_kind {
    MOTION_PAGES, /* the shown page, and nothing in between */
    MOTION_ISLAND, /* a turn */
    MOTION_LANDING, /* a turn without a player */
    MOTION_SCENE
} motion_kind_t;

/* Smooth motion: see motion.h. The rules never read it. */
typedef struct motion {
    pacer_t pacer;
    motion_kind_t kind; /* of this wait */
    motion_kind_t announced; /* of the next one, if no turn waits */
    motion_kind_t shown; /* of the last picture presented */
    bool slides; /* it is known from where to where */
    bool composed; /* there is a picture of this wait */
    uint32_t start_ms, end_ms; /* of the slide */
    uint32_t presented_ms;
    map_place_t pointer; /* where it was presented */
} motion_t;

enum {
    MAX_PICKED = 32
};

/* What the player pointed at: see pick.h. */
typedef struct pick {
    bool from_picture; /* else only the place counts */
    int16_t x, y;
    int count;

    struct {
        int16_t number;
        uint32_t serial;
    } hits[MAX_PICKED];
} pick_t;

typedef struct game_hooks {
    void *context;
    void (*step)(game_t *g, game_place_t place, void *context); /* in place of any waiting; gives keys and mouse */
    void (*before_input)(game_t *g, void *context); /* at each turn on an island */
    void (*call)(game_t *g, sound_call_t call, int a, int b, int c, void *context);
    void (*at_game_start)(game_t *g,
                          void *context); /* in place of the new-game screen, when a trace begins an island */
    bool still; /* the objects and the computer get no turn */
    bool peaceful; /* units but for peasants get no turn */
} game_hooks_t;

struct game {
    const assets_t *assets;
    images_t images;
    renderer_t renderer;
    colors_t colors;
    keys_t keys;
    mouse_t mouse;
    sound_t sound;
    game_hooks_t hooks;
    const char *folder; /* of saved games and scores */
    modes_t modes;
    motion_t motion;
    pointer_live_t pointer;
    pick_t pick; /* of a press since the last turn */
    notice_t notice; /* a sign for what the original has no words for */
    uint32_t random_seed;
    bool ahead; /* this is a copy that looks ahead: see ahead.h */
    bool in_turn; /* an island waits for its next turn */
    bool key_repeat;
    uint8_t repeat_key; /* 0: none */
    uint32_t repeat_at_ms;
    uint8_t last_tick; /* the clock at the end of the last wait */
    unsigned outside_lookups; /* objects, cells or sides that do not exist were asked for */
    int8_t language; /* language_t */
    uint8_t side_names[1 + PEOPLE_COUNT][NAME_SIZE]; /* Pascal strings: the player's, then the peoples' */
    area_t areas[MAX_AREAS];
    int16_t area_count;
    int16_t line_width; /* for text at the right */

    /* ISLE.PAS */
    int16_t cheat_level;
    bool enemy_alive; /* an object of the computer had its turn */
    bool debug_mode;
    uint8_t island_result; /* island_result_t */
    int32_t money_shown;
    int16_t nearest, nearest_distance, in_range, touching; /* what the last search found */
    uint8_t message_lines[MESSAGE_LINES][MESSAGE_WIDTH + 1]; /* a ring of Pascal strings */
    int16_t message_top; /* the line to be written next */

    struct {
        uint8_t sound;
        int16_t priority;
    } pending;

    settings_t settings;
    uint8_t group_command; /* object_order_t, or COMMAND_RELEASE */

    struct { /* where the computer's dragon flies to */
        bool fixed;
        int16_t x, y;
    } target;

    bool fire_at_target;
    bool view_chasing; /* the view is catching up with the player's dragon */
    int16_t enemy_people;
    /* From here on bytes, not bool: a new best score is written over them, see scores_add. 0 is false. */
    uint8_t dragons_met;
    uint8_t unused[UNUSED_BYTES];
    uint8_t any_reserve;
    uint8_t enemy_builds;
    int16_t pointer_x, pointer_y; /* on the map */
    score_table_t scores;
    bool scores_locked; /* the file is another program's */

    /* ENGINE.PAS */
    tile_map_t map;
    uint8_t build_count[MAX_MAP_CELLS],
        block_count[MAX_MAP_CELLS]; /* what keeps homes, and other buildings, off a cell */
    int16_t view_x; /* in half tiles */
    int16_t view_y; /* in pixels */
    object_t objects[MAX_OBJECTS + 1];
    uint32_t serials[MAX_OBJECTS + 1]; /* not the original's: a slot that is used again gets another one */
    uint32_t next_serial;
    int16_t island;
    int16_t last_created; /* object */
    int16_t object_count;
    int8_t game_speed; /* 1 normal, 0 turbo */
    int8_t fast_scrolls;
    bool blink;
    int16_t turn, turn_mod24, turn_mod4;
    side_t sides[SIDE_SLOTS];
    plan_t plan;
    player_t players[SIDE_SLOTS];

    struct {
        int16_t x1, y1, x2, y2;
    } window;

    dragon_t dragons[SIDE_SLOTS];
    uint8_t mark_kind; /* 1: marked_unit goes where the player clicks next */
    int16_t marked_unit;
    uint8_t detail_level; /* 1 to 3 */
};

/* Ends the program from anywhere. */
void game_quit(game_t *g);

/* The same with a message, and exit code 1. eng_Quit, ISLE 1f50:0915 */
void game_fail(game_t *g, const char *message);

/* Random(limit) */
int game_random(game_t *g, int limit);

map_place_t map_place(int x, int y);

/* Where the view is. */
camera_t game_camera(const game_t *g);

#endif
