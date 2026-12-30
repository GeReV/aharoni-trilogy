#include "isle/game/view.h"

#include <stdlib.h>
#include <string.h>

#include "isle/game/tables.h"

enum {
    PICTURE_SHADOW = 12,
    PART_ACTION = 7, /* the rider's actions begin after it, by the dragon's counter */
    PART_BODY = 20,
    PART_REAR = 21,
    PART_TAIL = 22,
    MOST_DETAIL = 3
};

/* ---- the record ---- */

/* How far the next part lies behind: opposite to the way the dragon flew then. */
static void step_back(const dragon_t *d, int place, int *x, int *y)
{
    int direction = d->trail[place] % TRAIL_LENGTH;

    *x = -trail_steps[direction];
    *y = -trail_steps[(direction + 2) % TRAIL_LENGTH];
}

/* Raised by the height of the flight and by a wave that runs along the body. */
static void put_part(const dragon_t *d, view_dragon_t *view, int part, int x, int y)
{
    int bob = bob_heights[(d->phase + BOB_LENGTH - part * 2) % BOB_LENGTH];

    view->x[part] = (int16_t)x;
    view->shadow_y[part] = (int16_t)y;
    view->y[part] = (int16_t)(y - d->height - bob);
}

/* LayOutDragon, ISLE 1f50:1081 */
static void lay_out(const game_t *g, const dragon_t *d, view_dragon_t *view)
{
    int place = d->trail_pos % TRAIL_LENGTH, x = d->x, y = d->y, step_x, step_y;
    int bodies = g->detail_level < MOST_DETAIL ? g->detail_level : MOST_DETAIL;

    step_back(d, place, &step_x, &step_y);
    view->head_first = step_y > 0;
    view->count = bodies + 3;
    put_part(d, view, 0, x, y);

    for (int i = 1; i <= bodies + 1; i++) {
        step_back(d, place, &step_x, &step_y);
        place = place == 0 ? TRAIL_LENGTH - 1 : place - 1;
        x += 2 * step_x;
        y += step_y;
        put_part(d, view, i, x, y);
    }

    step_back(d, place, &step_x, &step_y);
    put_part(d, view, bodies + 2, x + step_x, y + step_y / 2);
}

/* The rider's actions are only seen when the head is the nearest part. */
static void choose_pictures(const dragon_t *d, view_dragon_t *view)
{
    bool acts = !view->head_first && d->counter > 0;

    view->pictures[0] = (uint8_t)(acts ? PART_ACTION + d->counter : d->trail[d->trail_pos % TRAIL_LENGTH]);
    view->facing = 0;

    if (acts) {
        view->facing = d->facing;
    }

    for (int i = 1; i < view->count - 2; i++) {
        view->pictures[i] = PART_BODY;
    }

    view->pictures[view->count - 2] = PART_REAR;
    view->pictures[view->count - 1] = PART_TAIL;
}

static void record_dragon(const game_t *g, int side, camera_t camera, view_dragon_t *view)
{
    const dragon_t *d = &g->dragons[side];

    view->visible = d->x >= camera.x - 32 && d->x <= camera.x + SCREEN_W + 32 && d->y >= camera.y - 64 &&
                    d->y <= camera.y + VIEW_H + 64;
    view->state = d->state;
    lay_out(g, d, view);
    choose_pictures(d, view);
}

void view_record(const game_t *g, view_t *view)
{
    size_t slots = (size_t)g->object_count + 1;

    view->map = g->map;
    view->camera = game_camera(g);
    view->count = g->object_count;
    memcpy(view->objects, g->objects, slots * sizeof view->objects[0]);
    memcpy(view->serials, g->serials, slots * sizeof view->serials[0]);
    view->order_count = objects_in_view(view->objects, view->count, view->camera, view->order);
    view->look.turn = g->turn;
    view->look.turn_mod4 = g->turn_mod4;
    view->look.blink = g->blink;
    view->look.marked = g->mark_kind == 1 ? g->marked_unit : 0;

    for (int side = 0; side < SIDES; side++) {
        record_dragon(g, side, view->camera, &view->dragons[side]);
    }

    view->far_dragon = g->dragons[0].y < g->dragons[1].y ? 0 : 1;
}

/* ---- the drawing ---- */

static void draw_extra(renderer_t *r, const images_t *images, int picture, int x, int y, int facing, camera_t camera)
{
    if (picture >= 0 && picture < EXTRA_COUNT && images->extra[picture].view.pixels != NULL) {
        render_on_map(r, &images->extra[picture], x, y, facing, camera);
    }
}

/* The parts that are nearer are drawn last. DrawDragon, ISLE 1f50:128a */
static void draw_dragon(const view_t *view, int side, const images_t *images, renderer_t *r)
{
    const view_dragon_t *d = &view->dragons[side];

    if (!d->visible) {
        return;
    }

    for (int i = 0; i < d->count; i++) {
        int part = d->head_first ? i : d->count - 1 - i;

        draw_extra(r, images, FIRST_DRAGON_IMAGE + side * DRAGON_IMAGES + d->pictures[part], d->x[part], d->y[part],
                   part == 0 ? d->facing : 0, view->camera);
    }
}

void view_draw_things(const view_t *view, const images_t *images, renderer_t *r)
{
    for (int side = 0; side < SIDES; side++) {
        const view_dragon_t *d = &view->dragons[side];

        for (int i = 0; d->visible && i < d->count; i++) {
            draw_extra(r, images, PICTURE_SHADOW, d->x[i], d->shadow_y[i], 0, view->camera);
        }
    }

    for (int i = 0; i < view->order_count; i++) {
        object_draw(r, images, view->objects, view->order[i], &view->look, view->camera);
    }

    draw_dragon(view, view->far_dragon, images, r);
    draw_dragon(view, 1 - view->far_dragon, images, r);
}

void view_draw(const view_t *view, const assets_t *assets, const images_t *images, renderer_t *r)
{
    render_map(r, &assets->tiles, &view->map, view->camera);
    view_draw_things(view, images, r);
}

/* ---- in between ---- */

/* Equal ways are rounded alike: things that move together stay together. */
static int on_the_way(int from, int to, int progress)
{
    return from + (to - from) * progress / SLIDE_END;
}

static bool is_far(int x1, int y1, int x2, int y2)
{
    return abs(x2 - x1) > FARTHEST_SLIDE || abs(y2 - y1) > FARTHEST_SLIDE;
}

static bool is_same_object(const view_t *from, const view_t *to, int number)
{
    return number <= from->count && number <= to->count && from->serials[number] == to->serials[number];
}

static bool can_object_slide(const view_t *from, const view_t *to, int number)
{
    if (!is_same_object(from, to, number)) {
        return false;
    }

    const object_t *a = &from->objects[number], *b = &to->objects[number];

    if (a->order == ORDER_TRAIN || b->order == ORDER_TRAIN || (a->kind == KIND_SHIP && a->facing != b->facing)) {
        return false;
    }

    return a->kind == KIND_MISSILE || !is_far(a->x, a->y, b->x, b->y);
}

static void slide_object(object_t *o, const object_t *to, int progress)
{
    o->x = (int16_t)on_the_way(o->x, to->x, progress);
    o->y = (int16_t)on_the_way(o->y, to->y, progress);

    if ((o->kind == KIND_PARTICLE || o->kind == KIND_FIRE_BALL) && to->kind == o->kind) {
        o->extra.air.height = (int16_t)on_the_way(o->extra.air.height, to->extra.air.height, progress);
    }
}

static void slide_dragon(view_dragon_t *d, const view_dragon_t *to, int progress)
{
    bool starts_again = d->state == DRAGON_BEATEN && to->state != DRAGON_BEATEN;

    if (starts_again || d->count != to->count || is_far(d->x[0], d->shadow_y[0], to->x[0], to->shadow_y[0])) {
        return;
    }

    for (int i = 0; i < d->count; i++) {
        d->x[i] = (int16_t)on_the_way(d->x[i], to->x[i], progress);
        d->y[i] = (int16_t)on_the_way(d->y[i], to->y[i], progress);
        d->shadow_y[i] = (int16_t)on_the_way(d->shadow_y[i], to->shadow_y[i], progress);
    }
}

/* The view that goes up comes to things that were above it. They are the farthest. */
static void add_from_above(const view_t *from, const view_t *to, view_t *between)
{
    int16_t added[MAX_OBJECTS];
    int count = 0;

    for (int i = 0; i < to->order_count; i++) {
        int number = to->order[i];

        if (is_same_object(from, to, number) && from->objects[number].y < from->camera.y &&
            between->objects[number].y >= between->camera.y) {
            added[count++] = (int16_t)number;
        }
    }

    if (count == 0 || count + between->order_count > MAX_OBJECTS) {
        return;
    }

    memmove(between->order + count, between->order, (size_t)between->order_count * sizeof between->order[0]);
    memcpy(between->order, added, (size_t)count * sizeof added[0]);
    between->order_count += count;
}

void view_between(const view_t *from, const view_t *to, int progress, view_t *between)
{
    size_t slots = (size_t)from->count + 1;

    between->map = from->map;
    between->camera = from->camera;
    memcpy(between->objects, from->objects, slots * sizeof from->objects[0]);
    memcpy(between->serials, from->serials, slots * sizeof from->serials[0]);
    between->count = from->count;
    memcpy(between->order, from->order, (size_t)from->order_count * sizeof from->order[0]);
    between->order_count = from->order_count;
    between->look = from->look;
    memcpy(between->dragons, from->dragons, sizeof from->dragons);
    between->far_dragon = from->far_dragon;

    if (is_far(from->camera.x, from->camera.y, to->camera.x, to->camera.y)) {
        return;
    }

    between->camera.x = on_the_way(from->camera.x, to->camera.x, progress);
    between->camera.y = on_the_way(from->camera.y, to->camera.y, progress);

    for (int i = 1; i <= from->count; i++) {
        if (can_object_slide(from, to, i)) {
            slide_object(&between->objects[i], &to->objects[i], progress);
        }
    }

    for (int side = 0; side < SIDES; side++) {
        slide_dragon(&between->dragons[side], &to->dragons[side], progress);
    }

    add_from_above(from, to, between);
}
