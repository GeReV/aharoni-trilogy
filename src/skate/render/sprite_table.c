#include "skate/render/sprite_table.h"

#include <stddef.h>

enum {
    MAX_RUNS = 3
};

/* count sprites of a sheet, from index on, into the slots from slot on. */
typedef struct sprite_run {
    int slot;
    sheet_id_t sheet;
    int index, count;
} sprite_run_t;

/* eng_LoadLevelGraphics, SKATE 1c62:106e; scn_LoadIntro, 19c7:000a; menu_DrawBackdrop, 196c:00c7 */
static const sprite_run_t set_runs[SPRITES_NONE][MAX_RUNS] = {
    {{0x7D, SHEET_LEVEL0, 0, 2}, {0x7F, SHEET_LEVEL4, 4, 2}, {0x81, SHEET_LEVEL5, 20, 1}},
    {{0x7D, SHEET_LEVEL1, 0, 30}},
    {{0x7D, SHEET_LEVEL2, 0, 8}},
    {{0x7D, SHEET_LEVEL3, 0, 26}},
    {{0x7D, SHEET_LEVEL4, 0, 42}},
    {{0x7D, SHEET_LEVEL5, 0, 25}},
    {{0x7D, SHEET_LEVEL6, 0, 17}, {0x8E, SHEET_LEVEL1, 0, 30}},
    {{0x7D, SHEET_LEVEL7, 0, 12}},
    {{0x7D, SHEET_INTRO, 0, 13}},
    {{0x7D, SHEET_MENU, 0, 6}, {0x83, SHEET_LEVEL7, 0, 5}},
};

void sprite_table_load(sprite_table_t *table, const assets_t *assets, sprite_set_t set)
{
    for (int slot = 0; slot < SPRITE_SLOTS; slot++) {
        table->slots[slot] = slot < FIRST_LEVEL_SLOT ? &assets->sheets[SHEET_COMMON][slot] : NULL;
    }

    if (set == SPRITES_NONE) {
        return;
    }

    for (int i = 0; i < MAX_RUNS; i++) {
        const sprite_run_t *run = &set_runs[set][i];

        for (int k = 0; k < run->count; k++) {
            table->slots[run->slot + k] = &assets->sheets[run->sheet][run->index + k];
        }
    }
}
