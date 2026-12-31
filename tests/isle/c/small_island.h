/* small_island.h: a small game with an island on which the real rules run: grass, a home and a dragon for each side. */
#ifndef ISLE_SMALL_ISLAND_H
#define ISLE_SMALL_ISLAND_H

#include "isle/game/input.h"
#include "isle/game/motion.h"
#include "isle/game/object_table.h"
#include "isle/game/picture.h"
#include "isle/game/tables.h"
#include "isle/game/turn.h"
#include "isle/game/wait.h"
#include "tests/isle/c/small_game.h"

enum {
    GRASS = 0x60
};

/* Of 60x40 cells, the view at 80, 160. The player's dragon flies in its middle, the other one far away. */
static void small_island_start(void)
{
    small_game_start(true);
    g.map.width = 60;
    g.map.height = 40;
    memset(g.map.cells, GRASS, sizeof g.map.cells);

    for (int i = 0; i < 256; i++) {
        small_assets.tiles.infos[i].terrain = 3;
        small_assets.tiles.tiles[i] = small_square(i, 16, 16);
    }

    for (int i = 0; i < 80; i++) {
        g.images.extra[i].view = small_square(230, 6, 6);
    }

    g.view_x = 10;
    g.view_y = 160;
    g.detail_level = 3;
    g.cheat_level = 2;
    g.island = 1;
    g.settings.level = 1;
    g.turn = 100;

    for (int side = 0; side < SIDES; side++) {
        building_new(&g, 100 + 700 * side, 300, KIND_HOME, side);
        g.players[side].money = 500 * DOLLAR;
        g.sides[side].home_x = g.dragons[side].x = (int16_t)(100 + 700 * side);
        g.sides[side].home_y = g.dragons[side].y = 300;
        g.sides[side].grow_limit = 1000;
        g.dragons[side].state = DRAGON_FLYING;
        g.dragons[side].height = 40;
    }

    g.dragons[0].x = g.pointer_x = 240;
    g.dragons[0].y = g.pointer_y = 256;
}

static inline object_t *small_island_walker(int x, int y, int to_x)
{
    object_t *o = unit_new(&g, x, y, picture_of(KIND_SWORDSMEN), KIND_SWORDSMEN, ORDER_GO, OWNER_PLAYER);

    o->hp = o->full_hp = 40;
    o->mode = MODE_READY;
    o->dest_x = (int16_t)to_x;
    o->dest_y = (int16_t)y;
    return o;
}

/* The mouse goes to this column of the picture, level with the player's dragon. */
static inline void small_island_point(int x, uint32_t delay_ms)
{
    headless_push_place(x, 114, delay_ms);
}

/* As play_island does it. */
static inline void small_island_turn(void)
{
    turn_begin(&g);
    motion_settle(&g);
    render_set_draw_page(&g.renderer, (uint8_t)(1 - g.renderer.shown_page));
    input_player(&g);
    picture_draw_map(&g);
    picture_draw(&g);
    picture_draw_pointer(&g);
    render_show_page(&g.renderer, g.renderer.draw_page);
    wait_turn(&g);
    turn_finish(&g);
}

#endif
