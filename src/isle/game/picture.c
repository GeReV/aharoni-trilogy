#include "isle/game/picture.h"

#include "isle/game/land.h"
#include "isle/game/object_table.h"
#include "isle/game/tables.h"
#include "isle/game/view.h"

void picture_draw_map(game_t *g)
{
    render_map(&g->renderer, &g->assets->tiles, &g->map, game_camera(g));
}

void picture_animate_tiles(game_t *g)
{
    render_animate_tiles(&g->map, &g->assets->tiles, g->view_x / 2, g->view_y / TILE_SIZE, g->turn);
}

void picture_draw(game_t *g)
{
    static view_t view;

    view_record(g, &view);
    view_draw_things(&view, &g->images, &g->renderer);
}

void picture_draw_pointer(game_t *g)
{
    render_on_map(&g->renderer, &g->images.map[IMAGE_POINTER + (g->mark_kind & 1)], g->pointer_x, g->pointer_y, 0,
                  game_camera(g));
}

void picture_center_on(game_t *g, int number)
{
    const object_t *o = object_at(g, number);
    int right = g->map.width * 2 - 40, bottom = g->map.height * TILE_SIZE - VIEW_H;
    int x = (o->x - 160) / 8, y = o->y - 96;

    g->dragons[OWNER_PLAYER].x = o->x;
    g->dragons[OWNER_PLAYER].y = o->y;
    x = x < 0 ? 0 : x;
    y = y < 0 ? 0 : y;
    g->view_x = (int16_t)(x > right ? right : x);
    g->view_y = (int16_t)(y > bottom ? bottom : y);
}

/* ---- the small map ---- */

typedef struct tile_color {
    uint8_t last; /* tile, from the one after the row before */
    uint8_t color;
} tile_color_t;

static const tile_color_t tile_colors[] = {
    {0x01, 0xC4}, {0x05, 0x22}, {0x17, 0xC4}, {0x1B, 0xE2}, {0x3B, 0x6A}, {0x4B, 0xBE},
    {0x5D, 0xDC}, {0x66, 0x27}, {0x6F, 0x26}, {0x77, 0xBE}, {0x81, 0xFA}, /* or the next one */
    {0x89, 0xCB}, {0x99, 0x38}, {0xB9, 0xD2}, {0xCB, 0x38}, {0xFF, 0x22},
};

static uint8_t color_of_tile(game_t *g, uint8_t tile)
{
    int i = 0;

    while (tile > tile_colors[i].last) {
        i++;
    }

    if (tile_colors[i].color == 0xFA) {
        return (uint8_t)(game_random(g, 2) == 0 ? 0xFA : 0xFB);
    }

    return tile_colors[i].color;
}

static void draw_small_object(game_t *g, const object_t *o, int left, int top, int scale)
{
    int x = o->x * scale / TILE_SIZE + left, y = o->y * scale / TILE_SIZE + top;
    int color = player_of(g, o)->color % FLAG_COLORS;
    bool unit = o->kind >= KIND_PEASANT && o->kind <= KIND_ELEPHANT;

    if ((unit || o->kind >= KIND_HOME) && x >= 0 && x < SCREEN_W && y >= 0 && y < SCREEN_H) {
        render_pixel(&g->renderer, x, y, color_shades[color][unit ? 0 : 1]);
    }
}

void picture_small_map(game_t *g, int x, int y, int scale, bool border)
{
    int width = g->map.width * scale, height = g->map.height * scale;
    int left = x - width / 2, top = y - height / 2;

    if (border) {
        render_round_box(&g->renderer, left - 2, top - 2, width + 4, height + 4);
    }

    for (int column = 0; column < g->map.width; column++) {
        for (int row = 0; row < g->map.height; row++) {
            int cell_x = left + column * scale, cell_y = top + row * scale;
            uint8_t color = color_of_tile(g, land_tile(g, column * g->map.height + row));

            render_fill(&g->renderer, cell_x, cell_y, cell_x + scale - 1, cell_y + scale - 1, color);
        }
    }

    for (int i = 1; i <= g->object_count; i++) {
        draw_small_object(g, &g->objects[i], left, top, scale);
    }
}
