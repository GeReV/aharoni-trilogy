/* hud.h: the panel below the playfield: score, energy, lives and the six item slots with their cursor. Each routine
 * draws on both pages, flipping twice, so the page drawn on is the same after it. */
#ifndef SKATE_GAME_HUD_H
#define SKATE_GAME_HUD_H

#include <stdbool.h>
#include <stdint.h>

#include "skate/game/game.h"

enum {
    MAX_ENERGY = 71,
    MAX_SCORE = 9999999,
    HUD_ITEM_SLOTS = 6
};

/* hud_MoveCursor, SKATE 1000:0c81 */
void hud_move_cursor(game_t *g, int slot);

/* hud_RemoveItem, SKATE 1000:0d87 */
void hud_remove_item(game_t *g, int slot);

/* hud_ResetSlots, SKATE 1000:0e0b */
void hud_reset_slots(game_t *g);

/* At most MAX_ENERGY. Below 30 the pages get different colours, so the bar flashes. hud_SetEnergy, SKATE 1000:0f61 */
void hud_set_energy(game_t *g, int energy);

/* hud_DrawLives, SKATE 1000:100e */
void hud_draw_lives(game_t *g);

/* At most MAX_SCORE. hud_SetScore, SKATE 1000:24c4 */
void hud_set_score(game_t *g, int32_t score);

/* Each page shows another picture of the item when it has two. hud_PutIcon, SKATE 1000:5209 */
void hud_put_icon(game_t *g, int slot, int sprite, int frames);

/* False, with nothing drawn, when all six slots are full. hud_AddItem, SKATE 1000:52b2 */
bool hud_add_item(game_t *g, int sprite, int frames);

#endif
