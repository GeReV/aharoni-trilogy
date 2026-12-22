#include "skate/game/hud.h"

#include <stdio.h>

#include "skate/game/text.h"

enum {
    CURSOR_SPRITE = 87,
    SLOT_X = 18,
    SLOT_W = 24
};

void hud_move_cursor(game_t *g, int slot)
{
    for (int k = 0; k <= 1; k++) {
        game_flip_page(g);
        int x = g->hud_cursor * SLOT_W + SLOT_X + 8;
        render_fill(&g->renderer, x, 229, x + 7, 232, 0);
        game_put_sprite(g, slot * SLOT_W + SLOT_X + 8, 229, 8, 4, CURSOR_SPRITE);
    }
    g->hud_cursor = (int8_t)slot;
}

void hud_remove_item(game_t *g, int slot)
{
    if (slot <= 0 || g->hud_slots[slot] <= 0) {
        return;
    }
    g->hud_slots[slot] = 0;
    hud_move_cursor(g, 0);
    for (int k = 0; k <= 1; k++) {
        game_flip_page(g);
        render_fill(&g->renderer, slot * SLOT_W + SLOT_X, 204, slot * SLOT_W + SLOT_X + 23, 228, 0);
    }
}

void hud_reset_slots(game_t *g)
{
    for (int i = 0; i < HUD_SLOTS; i++) {
        g->hud_slots[i] = 0;
    }
    g->hud_slots[0] = 1;
    g->hud_cursor = 0;
    hud_move_cursor(g, 0); /* twice, as in the original */
    hud_move_cursor(g, 0);
    for (int k = 0; k <= 1; k++) {
        game_flip_page(g);
        render_fill(&g->renderer, 42, 204, 185, 231, 0);
    }
}

void hud_set_energy(game_t *g, int energy)
{
    if (energy > MAX_ENERGY) {
        energy = MAX_ENERGY;
    }
    g->player.energy = (int8_t)energy;
    for (int k = 0; k <= 1; k++) {
        game_flip_page(g);
        uint8_t color = k == 1 && energy < 30 ? 0x36 : 0x20;
        render_fill(&g->renderer, 201, 220, energy + 201, 230, color);
        render_fill(&g->renderer, energy + 201, 220, 272, 230, 0);
    }
}

void hud_draw_lives(game_t *g)
{
    char digits[8];
    uint8_t text[3]; /* a String[2] */

    snprintf(digits, sizeof digits, "%d", g->player.lives);
    text_set(text, sizeof text, digits);
    for (int k = 0; k <= 1; k++) {
        game_flip_page(g);
        render_fill(&g->renderer, 303, 212, 310, 223, 0);
        text_draw(g, 303, 212, text);
    }
}

void hud_set_score(game_t *g, int32_t score)
{
    char digits[16];
    uint8_t text[8]; /* a String[7] */

    if (score > MAX_SCORE) {
        score = MAX_SCORE;
    }
    g->score = score;
    snprintf(digits, sizeof digits, "%7ld", (long)score);
    text_set(text, sizeof text, digits);
    for (int k = 0; k <= 1; k++) {
        game_flip_page(g);
        render_fill(&g->renderer, 209, 201, 264, 212, 0);
        text_draw(g, 209, 202, text);
    }
}

void hud_put_icon(game_t *g, int slot, int sprite, int frames)
{
    const sprite_t *first = game_sprite(g, sprite);
    int width = first != NULL ? first->view.width / 4 * 4 : 0; /* the first picture's size, for both */
    int height = first != NULL ? first->view.height : 0;

    g->hud_slots[slot] = (int16_t)sprite;
    frames--;
    for (int k = 0; k <= 1; k++) {
        game_flip_page(g);
        game_put_sprite(g, SLOT_W * slot + SLOT_X, 204, width, height, sprite + k * frames);
    }
}

bool hud_add_item(game_t *g, int sprite, int frames)
{
    int i = 1;

    while (i <= HUD_ITEM_SLOTS && g->hud_slots[i] > 0) {
        i++;
    }
    if (frames != 2) {
        frames = 1;
    }
    if (i > HUD_ITEM_SLOTS) {
        return false;
    }
    hud_put_icon(g, i, sprite, frames);
    return true;
}
