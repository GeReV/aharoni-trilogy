/* game.h: all of the game's state. Its members are the original's variables, named without their prefixes where that
 * is clear; where the original's numbering means something, it is kept (actors 1 to 150, object flags 1 to 100). */
#ifndef SKATE_GAME_GAME_H
#define SKATE_GAME_GAME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/notice.h"
#include "common/pacer.h"
#include "skate/game/keys.h"
#include "skate/game/songs.h"
#include "skate/game/sound.h"
#include "skate/game/types.h"
#include "skate/render/assets.h"
#include "skate/render/colors.h"
#include "skate/render/picture.h"
#include "skate/render/render.h"
#include "skate/render/sprite_table.h"

enum {
    PUFF_COUNT = 10,
    HUD_SLOTS = 7,     /* 0 is the hand, 1 to 6 hold items */
    MESSAGE_SIZE = 41, /* a Pascal String[40]: the length, then the characters */
    SCORE_ENTRIES = 10,
    NAME_SIZE = 11, /* a Pascal String[10] */
    MENU_LINES = 6,
    MENU_TEXT_SIZE = 14, /* a Pascal String[13] */
    SCENE_OBJECTS = 21
};

/* Who is who from one picture to the next. Everything else gets a serial from FIRST_SERIAL on. */
typedef enum picture_id {
    ID_PLAYER = 1,
    ID_ARM = 2,
    ID_HINT_PAPER = 3,
    ID_HINT_PIECE = 3, /* and the piece's number, 1 to 21 */
    FIRST_SERIAL = 25
} picture_id_t;

/* Where an update starts: at eng_WaitNextFrame, or at a picture of a scene that has no pace. */
typedef enum game_place {
    PLACE_FRAME = 0,
    PLACE_PASS = 1
} game_place_t;

typedef struct game game_t;

/* For the trace runner; all NULL in the real game. With them, the waits neither sleep nor run the sound by time. */
typedef struct game_hooks {
    void *context;
    void (*after_init)(game_t *g, void *context); /* after eng_InitGame */
    void (*before_update)(game_t *g, game_place_t place, void *context);
    uint8_t (*before_key_wait)(game_t *g, void *context); /* the key, when none is waiting */
    void (*at_game_start)(game_t *g, void *context);       /* game_PlayGame has set the level and the objects */
} game_hooks_t;

typedef struct game_options {
    uint32_t seed;
    const char *scores_path;
    const songs_t *songs;
    sound_mode_t sound;
    bool key_repeat; /* a held key is pressed again and again, as on a PC keyboard */
    bool original; /* starts with every improvement off; F9 switches between the original and the improved game */
    bool smooth;   /* improvement: smooth motion, F8 */
    unsigned fps;  /* pictures a second of smooth motion, MIN_FPS to MAX_FPS; 0: DEFAULT_FPS */
    bool skip_intro;
    bool quiet; /* for traces: no random enemies, though their random number is still drawn */
    game_hooks_t hooks;
    chip_writer_t chip_write; /* told each write to the sound chips, with hooks.context; NULL for none */
} game_options_t;

/* The high scores, as the file "hiscores" holds them. Entries 1 to 10; names are Pascal strings of length 10. */
typedef struct score_table {
    int32_t scores[SCORE_ENTRIES + 1];
    uint8_t names[SCORE_ENTRIES + 1][NAME_SIZE];
} score_table_t;

/* scn_TObj: a thing of the intro, or a firework. */
typedef struct scene_object {
    int16_t x, y, vx, vy;
    int16_t div_y; /* a layer's parallax divisors; a firework's age */
    int16_t div_x; /* a firework's fuse: updates until a rocket bursts, -1 for a spark */
    int16_t sprite;
    uint8_t state; /* 0 free; 1 a layer behind; 2, 3 in front */
    uint32_t serial;
} scene_object_t;

typedef struct puff {
    int16_t x, y, frame;
    uint32_t serial;
} puff_t;

typedef struct player {
    int16_t x, y;  /* the back wheel, on the ground */
    int16_t y2;    /* the front wheel */
    int16_t vx, vy;
    int16_t pose;  /* a sprite */
    int16_t overlay_sprite;
    int8_t facing; /* -8 left, 8 right */
    int8_t energy;
    int8_t lives;
    uint8_t state; /* player_state_t */
    int16_t y_prev_frame, y_at_frame;
    bool back_in_air, front_in_air; /* ply_Y1InAir, ply_Y2InAir */
} player_t;

/* Smooth motion: see motion.h. The game's rules never read it. */
typedef struct motion {
    pacer_t pacer;
    slide_t slide;             /* what the screen shows, on its way */
    uint32_t start_ms, end_ms; /* of the slide */
    uint32_t until_ms;         /* when the next update is expected */
    bool active;
    bool composed; /* a picture of this slide was drawn */
    bool holds_level; /* the screen shows a picture of a level that was drawn between two updates */
} motion_t;

/* The skater and the view at a step. */
typedef struct quick_place {
    int32_t x, y;
    int32_t view_x, view_y; /* in quarter pixels */
} quick_place_t;

enum {
    QUICK_KEYS = 4
};

/* Faster movement: see quick.h. */
typedef struct quick {
    bool playing; /* level_play is running, and not for a trace */
    bool moving;  /* the last step moved the skater */
    bool tapped[QUICK_KEYS];
    uint8_t step;               /* the next one due, of the four that an update has */
    uint8_t cell;               /* riding: steps until the board is where the player is */
    uint8_t fall_step;          /* in the air: of the four that change the speed once */
    bool steering;    /* in the air: a riding key is down, and columns change at column_step */
    uint8_t column_step;
    uint8_t turn_wait; /* steps until the skater may turn round in the air again */
    int8_t behind; /* pixels from the player's column to the board */
    int8_t view_way_x; /* which way the view last moved: -1, 1; 0 not at all */
    int8_t view_way_y;
    int16_t below, below2; /* how far the wheels were below the player's when the cell began */
    uint8_t rise;          /* steps until that is made up for */
    int16_t last_x, last_y; /* the player after the last step */
    int32_t view_x, view_y; /* in quarter pixels */
    uint32_t clock_ms, step_ms; /* when step 0 was due; when the last step was */
    quick_place_t from, to; /* the last step's */
} quick_t;

struct game {
    const assets_t *assets;
    game_hooks_t hooks;
    const char *scores_path;
    bool key_repeat;
    bool quiet;
    uint8_t repeat_key; /* 0: none */
    uint32_t repeat_at_ms;
    uint8_t last_tick; /* eng_LastTick: the low byte of the clock's count at the last update */
    sound_t sound;
    bool in_intro;           /* its credits follow the song: the sound card stays until its end */
    bool switch_after_intro; /* F7 was pressed in it */
    const tile_set_t *tile_set; /* of the map */
    uint8_t font; /* fnt_Cur */
    uint8_t menu_text[MENU_LINES + 1][MENU_TEXT_SIZE]; /* lines 1 to 6, Pascal strings: the menu changes them */
    scene_object_t scene[SCENE_OBJECTS + 1]; /* 1 to 21 */
    int16_t rocket_count;
    uint8_t intro_key_hit;
    sprite_table_t sprites;
    renderer_t renderer;
    colors_t colors;
    keys_t keys;
    uint32_t random_seed;
    picture_recorder_t pictures;
    bool original; /* all improvements are off, whatever they are set to */
    bool smooth;
    notice_t notice;
    motion_t motion;
    quick_t quick;
    uint32_t update_ms; /* when the tick of the last update began */
    uint32_t pass_ms; /* when the last pass was due to end */
    uint32_t fade_step; /* the last fade step's number, counted from the program's start */
    bool in_level; /* level_play waits for its next update: that can be worked out ahead */
    bool ahead; /* this is the copy that looks ahead: see ahead.h */
    uint32_t next_serial;
    int16_t origin_x, origin_y; /* the player's, as picture_item_t has it: turning in the air and hanging move it */
    unsigned outside_lookups; /* terrain_surface_at was asked about a place outside the map's memory */

    /* the main program's */
    puff_t puffs[PUFF_COUNT];
    int16_t puff_count;
    int16_t hud_slots[HUD_SLOTS];
    int8_t hud_cursor;
    int32_t score;
    bool landed; /* col_Landed */
    bool freeze; /* scr_Freeze */
    bool exit_open;
    int16_t cycle_rgb[4]; /* 1 to 3 */
    int16_t cycle_channel;
    int16_t hs_pos, hs_i;
    int16_t message_timer, message_y;
    uint8_t message[MESSAGE_SIZE];
    bool object_flags[OBJECT_FLAGS + 1];
    uint16_t next_level;
    int16_t event; /* sound_effect_t, played at the next update */

    /* ENGINE's */
    int16_t scr_x; /* in columns of 8 pixels */
    int16_t scr_y; /* in pixels */
    tile_map_t map; /* a copy: levels change it; cells past width x height keep what an earlier map left there */
    tile_attribute_t tile_attributes[MAX_TILES];
    uint8_t tile_count;
    int16_t frame_count;
    uint8_t result; /* game_result_t */
    score_table_t hi;
    player_t player;
    int16_t weapon_cooldown, weapon, aim;
    uint8_t actor_top;
    actor_t actors[ACTOR_SLOTS + 1];
    uint8_t page; /* the page drawn on */
    uint8_t last_scan;
    int16_t last_slot;
    uint8_t level;
    int8_t detail; /* 0 to 2 */
};

/* Refuses art whose maps have not the original's size, or have fewer tiles: the rules put things at fixed places of the
 * maps, and tiles into them by number. The error names the map. */
bool game_check_assets(const assets_t *assets, char *error, size_t error_size);

/* The original's main program, without its question about the sound card. Returns when the player chooses the end.
 * entry, SKATE 1000:94c7 */
void game_run(const assets_t *assets, const game_options_t *options);

/* Ends the program, from inside a wait. */
void game_quit(game_t *g);

/* eng_Sprites[sprite]; NULL where nothing is loaded. */
const sprite_t *game_sprite(const game_t *g, int sprite);

/* For a thing that has just appeared: no other has had it. */
uint32_t game_new_serial(game_t *g);

/* Page := 1 - Page, then SetDrawPage(Page * 75). */
void game_flip_page(game_t *g);

/* vga_PutSprite(x, y, width / 4, height, Sprites[sprite].Ptr): the top left of the sprite's picture, on the screen,
 * cut to the picture when it is smaller. */
void game_put_sprite(game_t *g, int x, int y, int width, int height, int sprite);

/* Where scr_X and scr_Y put the view. */
camera_t game_camera(const game_t *g);

/* Map MAP_INTRO or a level's: its tiles, its tiles' attributes and its cells, which the game may change. Cells past
 * the map's size keep what an earlier map left there. eng_LoadLevelMap, SKATE 1c62:0907 */
void game_load_map(game_t *g, int map);

#endif
