#include "isle/game/picture.h"

#include "isle/game/land.h"
#include "isle/game/object_table.h"
#include "isle/game/tables.h"
#include "isle/render/objects.h"

enum {
    PICTURE_SHADOW = 12,
    PART_ACTION = 7, /* the rider's actions begin after it, by the dragon's counter */
    PART_BODY = 20,
    PART_REAR = 21,
    PART_TAIL = 22,
    MAX_PARTS = 6, /* the head, up to three of the body, the rear and the tail */
    MOST_DETAIL = 3
};

void picture_draw_map(game_t *g)
{
    render_map(&g->renderer, &g->assets->tiles, &g->map, game_camera(g));
}

void picture_animate_tiles(game_t *g)
{
    render_animate_tiles(&g->map, &g->assets->tiles, g->view_x / 2, g->view_y / TILE_SIZE, g->turn);
}

/* ---- dragons ---- */

typedef struct part {
    int x, y;
} part_t;

typedef struct layout {
    bool visible;
    bool head_first; /* the head is farther than the tail */
    int count; /* parts of the body, without head, rear and tail */
    part_t parts[MAX_PARTS];
} layout_t;

/* How far the next part lies behind: opposite to the way the dragon flew then. */
static part_t step_back(const dragon_t *d, int place)
{
    int direction = d->trail[place] % TRAIL_LENGTH;
    part_t step;

    step.x = -trail_steps[direction];
    step.y = -trail_steps[(direction + 2) % TRAIL_LENGTH];
    return step;
}

/* LayOutDragon, ISLE 1f50:1081 */
static void lay_out(const game_t *g, const dragon_t *d, layout_t *layout)
{
    int place = d->trail_pos % TRAIL_LENGTH;
    part_t at, step = step_back(d, place);

    at.x = d->x;
    at.y = d->y;
    layout->head_first = step.y > 0;
    layout->count = g->detail_level < MOST_DETAIL ? g->detail_level : MOST_DETAIL;
    layout->parts[0] = at;

    for (int i = 1; i <= layout->count + 1; i++) {
        step = step_back(d, place);
        place = place == 0 ? TRAIL_LENGTH - 1 : place - 1;
        at.x += 2 * step.x;
        at.y += step.y;
        layout->parts[i] = at;
    }

    step = step_back(d, place);
    at.x += step.x;
    at.y += step.y / 2;
    layout->parts[layout->count + 2] = at;
}

static void draw_extra(game_t *g, int picture, int x, int y, int facing)
{
    if (picture >= 0 && picture < EXTRA_COUNT && g->images.extra[picture].view.pixels != NULL) {
        render_on_map(&g->renderer, &g->images.extra[picture], x, y, facing, game_camera(g));
    }
}

/* Raised by the height of the flight and by a wave that runs along the body. */
static void draw_part(game_t *g, int side, const layout_t *layout, int part, int picture, int facing)
{
    const dragon_t *d = &g->dragons[side];
    int bob = bob_heights[(d->phase + BOB_LENGTH - part * 2) % BOB_LENGTH];
    const part_t *at = &layout->parts[part];

    draw_extra(g, FIRST_DRAGON_IMAGE + side * DRAGON_IMAGES + picture, at->x, at->y - d->height - bob, facing);
}

/* The parts that are nearer are drawn last. The rider's actions are only seen when that is the head. DrawDragon,
 * ISLE 1f50:128a */
static void draw_dragon(game_t *g, int side, const layout_t *layout)
{
    const dragon_t *d = &g->dragons[side];

    if (!layout->visible) {
        return;
    }

    int count = layout->count, head = d->trail[d->trail_pos % TRAIL_LENGTH];

    if (layout->head_first) {
        draw_part(g, side, layout, 0, head, 0);

        for (int i = 1; i <= count; i++) {
            draw_part(g, side, layout, i, PART_BODY, 0);
        }

        draw_part(g, side, layout, count + 1, PART_REAR, 0);
        draw_part(g, side, layout, count + 2, PART_TAIL, 0);
        return;
    }

    draw_part(g, side, layout, count + 2, PART_TAIL, 0);
    draw_part(g, side, layout, count + 1, PART_REAR, 0);

    for (int i = count; i >= 1; i--) {
        draw_part(g, side, layout, i, PART_BODY, 0);
    }

    if (d->counter > 0) {
        draw_part(g, side, layout, 0, PART_ACTION + d->counter, d->facing);
    } else {
        draw_part(g, side, layout, 0, head, 0);
    }
}

static bool is_dragon_visible(const game_t *g, const dragon_t *d)
{
    camera_t camera = game_camera(g);

    return d->x >= camera.x - 32 && d->x <= camera.x + SCREEN_W + 32 && d->y >= camera.y - 64 &&
           d->y <= camera.y + VIEW_H + 64;
}

/* ---- everything ---- */

static void draw_objects(game_t *g)
{
    int16_t order[MAX_OBJECTS];
    object_look_t look;
    camera_t camera = game_camera(g);
    int count = objects_in_view(g->objects, g->object_count, camera, order);

    look.turn = g->turn;
    look.turn_mod4 = g->turn_mod4;
    look.blink = g->blink;
    look.marked = g->mark_kind == 1 ? g->marked_unit : 0;

    for (int i = 0; i < count; i++) {
        object_draw(&g->renderer, &g->images, g->objects, order[i], &look, camera);
    }
}

void picture_draw(game_t *g)
{
    layout_t layouts[SIDES] = {{false, false, 0, {{0, 0}}}};

    for (int side = 0; side < SIDES; side++) {
        layout_t *layout = &layouts[side];

        layout->visible = is_dragon_visible(g, &g->dragons[side]);

        if (!layout->visible) {
            continue;
        }

        lay_out(g, &g->dragons[side], layout);

        for (int i = 0; i < layout->count + 3; i++) {
            draw_extra(g, PICTURE_SHADOW, layout->parts[i].x, layout->parts[i].y, 0);
        }
    }

    draw_objects(g);

    int first = g->dragons[0].y < g->dragons[1].y ? 0 : 1;

    draw_dragon(g, first, &layouts[first]);
    draw_dragon(g, 1 - first, &layouts[1 - first]);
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
