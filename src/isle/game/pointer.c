#include "isle/game/pointer.h"

#include "isle/game/modes.h"

enum {
    REACH_X = 100, /* how far it can be from the dragon */
    REACH_Y = 64
};

static int within(int value, int middle, int reach)
{
    if (value > middle + reach) {
        return middle + reach;
    }

    return value < middle - reach ? middle - reach : value;
}

/* Rounded down, below 0 too. */
static int half_of(int value)
{
    return (value - (value < 0 ? 1 : 0)) / 2;
}

host_mouse_mode_t pointer_mouse_mode(const game_t *g)
{
    (void)g;
    return HOST_MOUSE_MOTION;
}

static void put_live(pointer_live_t *live, int x, int y)
{
    live->x2 = x * 2;
    live->y2 = y * 2;
}

void pointer_begin_turn(game_t *g)
{
    pointer_live_t *live = &g->pointer;
    int16_t dx, dy;

    if (!modes_is_improved(g)) {
        if (live->active) {
            live->active = false;
            mouse_center(&g->mouse);
            mouse_shift(&g->mouse, half_of(live->x2) - g->pointer_x, half_of(live->y2) - g->pointer_y);
        }

        return;
    }

    if (!live->active) {
        live->active = true;
        mouse_take_motion(&g->mouse, &dx, &dy);
        put_live(live, g->pointer_x + dx, g->pointer_y + dy);
    } else if ((g->pointer_x != live->turn_x || g->pointer_y != live->turn_y) &&
               (half_of(live->x2) != g->pointer_x || half_of(live->y2) != g->pointer_y)) {
        put_live(live, g->pointer_x, g->pointer_y); /* the game put it there */
    }

    live->turn_x = g->pointer_x;
    live->turn_y = g->pointer_y;
}

void pointer_moved(game_t *g, int dx, int dy, map_place_t dragon)
{
    pointer_live_t *live = &g->pointer;

    if (g->dragons[OWNER_PLAYER].state != DRAGON_FLYING) {
        return;
    }

    live->x2 = within(live->x2 + dx, dragon.x * 2, REACH_X * 2);
    live->y2 = within(live->y2 + dy, dragon.y * 2, REACH_Y * 2);
}

map_place_t pointer_shown(const game_t *g, map_place_t dragon)
{
    const pointer_live_t *live = &g->pointer;
    map_place_t place = {g->pointer_x, g->pointer_y};

    if (!live->active) {
        return place;
    }

    if (g->mouse.key_control) {
        return dragon;
    }

    place.x = (int16_t)half_of(live->x2);
    place.y = (int16_t)half_of(live->y2);

    if (g->dragons[OWNER_PLAYER].state == DRAGON_FLYING) {
        place.x = (int16_t)within(place.x, dragon.x, REACH_X);
        place.y = (int16_t)within(place.y, dragon.y, REACH_Y);
    }

    return place;
}

void pointer_take_place(game_t *g)
{
    const dragon_t *d = &g->dragons[OWNER_PLAYER];
    map_place_t dragon = {d->x, d->y};

    if (g->pointer.active && d->state == DRAGON_FLYING && !g->mouse.key_control) {
        map_place_t place = pointer_shown(g, dragon);

        g->pointer_x = place.x;
        g->pointer_y = place.y;
    }
}

void pointer_steer(game_t *g)
{
    dragon_t *d = &g->dragons[OWNER_PLAYER];
    int16_t dx, dy;

    if (g->pointer.active) {
        pointer_take_place(g);
    } else {
        mouse_take_motion(&g->mouse, &dx, &dy);
        g->pointer_x = (int16_t)within((int16_t)(g->pointer_x + dx), d->x, REACH_X);
        g->pointer_y = (int16_t)within((int16_t)(g->pointer_y + dy), d->y, REACH_Y);
    }

    d->dir_x = (int16_t)((g->pointer_x > d->x) - (g->pointer_x < d->x));
    d->dir_y = (int16_t)((g->pointer_y > d->y) - (g->pointer_y < d->y));
}
