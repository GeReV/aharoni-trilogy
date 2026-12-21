/* sprite_table.h: which sprites the game has at hand. The original loads each scene's sprites over the last ones. */
#ifndef SKATE_RENDER_SPRITE_TABLE_H
#define SKATE_RENDER_SPRITE_TABLE_H

#include "skate/render/assets.h"

enum {
    SPRITE_SLOTS = 201,
    FIRST_LEVEL_SLOT = 125 /* before it, the sprites that are always there */
};

typedef enum sprite_set {
    SPRITES_LEVEL0,
    SPRITES_LEVEL1,
    SPRITES_LEVEL2,
    SPRITES_LEVEL3,
    SPRITES_LEVEL4,
    SPRITES_LEVEL5,
    SPRITES_LEVEL6,
    SPRITES_LEVEL7,
    SPRITES_INTRO,
    SPRITES_MENU,
    SPRITES_NONE
} sprite_set_t;

/* eng_Sprites. NULL: nothing is loaded there. */
typedef struct sprite_table {
    const sprite_t *slots[SPRITE_SLOTS];
} sprite_table_t;

void sprite_table_load(sprite_table_t *table, const assets_t *assets, sprite_set_t set);

#endif
