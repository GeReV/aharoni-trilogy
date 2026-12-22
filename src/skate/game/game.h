/* game.h: all of the game's state. Its members are the original's variables, named without their prefixes where that
 * is clear; where the original's numbering means something, it is kept (actors 1 to 150, object flags 1 to 100). */
#ifndef SKATE_GAME_GAME_H
#define SKATE_GAME_GAME_H

#include <stdbool.h>
#include <stdint.h>

#include "skate/game/keys.h"
#include "skate/game/types.h"
#include "skate/render/assets.h"
#include "skate/render/colors.h"
#include "skate/render/render.h"
#include "skate/render/sprite_table.h"

enum {
    PUFF_COUNT = 10,
    HUD_SLOTS = 7,     /* 0 is the hand, 1 to 6 hold items */
    MESSAGE_SIZE = 41, /* a Pascal String[40]: the length, then the characters */
    SCORE_ENTRIES = 10,
    NAME_SIZE = 11 /* a Pascal String[10] */
};

typedef struct puff {
    int16_t x, y, frame;
} puff_t;

typedef struct player {
    int16_t x, y;  /* the back wheel, on the ground */
    int16_t y2;    /* the front wheel */
    int16_t vx, vy;
    int16_t pose;  /* a sprite */
    int16_t overlay_sprite;
    int8_t facing; /* 0 left, 8 right */
    int8_t energy;
    int8_t lives;
    uint8_t state; /* player_state_t */
    int16_t y_prev_frame, y_at_frame;
    bool back_in_air, front_in_air; /* ply_Y1InAir, ply_Y2InAir */
} player_t;

typedef struct game {
    const assets_t *assets;
    sprite_table_t sprites;
    renderer_t renderer;
    colors_t colors;
    keys_t keys;
    uint32_t random_seed;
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
    int32_t hi_scores[SCORE_ENTRIES + 1];
    uint8_t hi_names[SCORE_ENTRIES + 1][NAME_SIZE];
    player_t player;
    int16_t weapon_cooldown, weapon, aim;
    uint8_t actor_top;
    actor_t actors[ACTOR_SLOTS + 1];
    uint8_t page; /* the page drawn on */
    uint8_t last_scan;
    int16_t last_slot;
    uint8_t level;
    int8_t detail; /* 0 to 2 */
} game_t;

#endif
