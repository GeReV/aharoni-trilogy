/* tables.h: the original's numbers for kinds of objects, for dragons and for the screens. */
#ifndef ISLE_GAME_TABLES_H
#define ISLE_GAME_TABLES_H

#include <stdint.h>

enum {
    CROP_COUNT = 3,
    CROP_RIPE = 3, /* a ripe field is so much above its crop's tile, a reaped one is the next */
    COIN_PILES = 8,
    MENU_LEVELS = 10,
    MENU_KINDS = 11,
    STAR_COLORS = 3,
    WAVE_LENGTH = 8,
    TRAIL_LENGTH = 8,
    BOB_LENGTH = 18,
    RISE_LENGTH = 9,
    DEBRIS_KINDS = 12,
    ORDER_KEYS = 6
};

/* The tiles of the three crops when sown. */
extern const uint8_t crop_cells[CROP_COUNT];

/* Places of the piles that show the money. */
extern const int8_t coin_columns[COIN_PILES], coin_rows[COIN_PILES];

/* How many buildings are on offer at each level, from 1 on, and in which order. */
extern const uint8_t menu_sizes[MENU_LEVELS], menu_kinds[MENU_KINDS];

/* By 1 + dir_x and 1 + dir_y: 0 right, 2 up, 4 left, 6 down. */
extern const uint8_t directions[3][3];

extern const uint8_t star_colors[STAR_COLORS];

/* How far each part of the title's dragon is up or down. */
extern const int8_t wave_heights[WAVE_LENGTH];

/* The x of a step in each of the eight directions; its y is that of the direction two further on. */
extern const int8_t trail_steps[TRAIL_LENGTH];

/* A flying dragon goes up and down; a rising one goes up. */
extern const int8_t bob_heights[BOB_LENGTH], rise_heights[RISE_LENGTH];

/* From KIND_HOME on: the first picture of its debris. */
extern const int16_t debris[DEBRIS_KINDS][2];

/* The key of an order in windows, the first letter of its English name: from ORDER_BUILD to ORDER_GO. */
extern const uint8_t order_keys[ORDER_KEYS];

/* All are 0 for a kind that the original's table does not have. */

/* The building that trains a unit. */
int trainer_of(int kind);

/* The first of its pictures. */
int picture_of(int kind);

/* Turns for each of the three stages. */
int build_time_of(int kind);

int hit_points_of(int kind);

/* In dollars. */
int price_of(int kind);

/* A turn, in 64ths of a dollar. */
int upkeep_of(int kind);

/* Of a new unit, and of a fully trained one. */
int least_strength_of(int kind);
int best_strength_of(int kind);

#endif
