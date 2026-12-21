#include <stdio.h>

#include "skate/render/sprite_table.h"
#include "tests/common/check.h"

static sprite_t sprites[SHEET_COUNT][MAX_SHEET_SPRITES];
static assets_t assets;
static sprite_table_t table;

/* Slots first to last are the sheet's sprites from index on. */
typedef struct run {
    sprite_set_t set;
    int first, last;
    sheet_id_t sheet;
    int index;
} run_t;

static const run_t runs[] = {
    {SPRITES_LEVEL0, 0x7D, 0x7E, SHEET_LEVEL0, 0},  {SPRITES_LEVEL0, 0x7F, 0x80, SHEET_LEVEL4, 4},
    {SPRITES_LEVEL0, 0x81, 0x81, SHEET_LEVEL5, 20}, {SPRITES_LEVEL1, 0x7D, 0x9A, SHEET_LEVEL1, 0},
    {SPRITES_LEVEL2, 0x7D, 0x84, SHEET_LEVEL2, 0},  {SPRITES_LEVEL3, 0x7D, 0x96, SHEET_LEVEL3, 0},
    {SPRITES_LEVEL4, 0x7D, 0xA6, SHEET_LEVEL4, 0},  {SPRITES_LEVEL5, 0x7D, 0x95, SHEET_LEVEL5, 0},
    {SPRITES_LEVEL6, 0x7D, 0x8D, SHEET_LEVEL6, 0},  {SPRITES_LEVEL6, 0x8E, 0xAB, SHEET_LEVEL1, 0},
    {SPRITES_LEVEL7, 0x7D, 0x88, SHEET_LEVEL7, 0},  {SPRITES_INTRO, 0x7D, 0x89, SHEET_INTRO, 0},
    {SPRITES_MENU, 0x7D, 0x82, SHEET_MENU, 0},      {SPRITES_MENU, 0x83, 0x87, SHEET_LEVEL7, 0},
};

static const sprite_t *expected(sprite_set_t set, int slot)
{
    if (slot < FIRST_LEVEL_SLOT) {
        return &sprites[SHEET_COMMON][slot];
    }

    for (size_t i = 0; i < sizeof runs / sizeof runs[0]; i++) {
        if (runs[i].set == set && slot >= runs[i].first && slot <= runs[i].last) {
            return &sprites[runs[i].sheet][runs[i].index + slot - runs[i].first];
        }
    }

    return NULL;
}

int main(void)
{
    for (int i = 0; i < SHEET_COUNT; i++) {
        assets.sheets[i] = sprites[i];
    }

    /* Down as well as up: what the set before had must be gone. */
    for (int i = 0; i <= 2 * SPRITES_NONE; i++) {
        sprite_set_t set = (sprite_set_t)(i <= SPRITES_NONE ? i : 2 * SPRITES_NONE - i);
        sprite_table_load(&table, &assets, set);

        for (int slot = 0; slot < SPRITE_SLOTS; slot++) {
            if (table.slots[slot] != expected(set, slot)) {
                fprintf(stderr, "set %d, slot %X\n", (int)set, (unsigned)slot);
                CHECK(!"a slot has its sprite");
            }
        }
    }

    return check_result();
}
