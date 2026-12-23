#include "skate/render/picture.h"

#include <assert.h>
#include <stdlib.h>
#include <string.h>

enum {
    RING_SIZE = 3,
    COLOR_NO_MAP = 0
};

/* Where an item is at some moment; what it is does not change on the way. */
typedef struct item_place {
    int x, y, x2, y2;
} item_place_t;

/* ---- recording ---- */

void picture_reset(picture_recorder_t *r)
{
    r->finished = 0;
}

picture_t *picture_begin(picture_recorder_t *r, const tile_set_t *set, const tile_map_t *map, camera_t camera)
{
    picture_t *p = &r->pictures[r->recording];

    p->set = set;
    p->camera = camera;
    p->count = 0;
    p->text_count = 0;
    p->map.width = 0;
    p->map.height = 0;

    if (set != NULL) {
        p->map.width = map->width;
        p->map.height = map->height;
        memcpy(p->map.cells, map->cells, (size_t)map->width * (size_t)map->height);
    }

    return p;
}

void picture_add(picture_t *p, const picture_item_t *item)
{
    if (p->count < MAX_PICTURE_ITEMS) {
        p->items[p->count++] = *item;
    }
}

void picture_add_text(picture_t *p, const font_t *font, int x, int y, const uint8_t *characters, size_t length)
{
    picture_item_t item;

    if (p->count == MAX_PICTURE_ITEMS || p->text_count == MAX_PICTURE_TEXTS) {
        return;
    }

    picture_text_t *text = &p->texts[p->text_count];
    text->font = font;
    text->length = (uint8_t)(length < PICTURE_TEXT_SIZE ? length : PICTURE_TEXT_SIZE);
    memcpy(text->characters, characters, text->length);
    memset(&item, 0, sizeof item);
    item.kind = ITEM_TEXT;
    item.x = (int16_t)x;
    item.y = (int16_t)y;
    item.text = (uint8_t)p->text_count++;
    picture_add(p, &item);
}

void picture_end(picture_recorder_t *r)
{
    r->recording = (uint8_t)((r->recording + 1) % RING_SIZE);

    if (r->finished < RING_SIZE - 1) {
        r->finished++;
    }
}

int picture_count(const picture_recorder_t *r)
{
    return r->finished;
}

const picture_t *picture_finished(const picture_recorder_t *r, int updates_ago)
{
    return &r->pictures[(r->recording + RING_SIZE - 1 - updates_ago) % RING_SIZE];
}

/* ---- drawing ---- */

static void draw_background(const picture_t *p, renderer_t *r, camera_t camera)
{
    if (p->set != NULL) {
        render_tile_map(r, p->set, &p->map, camera);
    } else {
        render_fill(r, 0, 0, SCREEN_W - 1, PLAYFIELD_H - 1, COLOR_NO_MAP);
    }
}

/* Exact: with the original's hop of mirrored sprites at the edges. */
static void draw_item(const picture_t *p, int i, renderer_t *r, camera_t camera, item_place_t at, bool exact)
{
    const picture_item_t *item = &p->items[i];

    switch (item->kind) {
    case ITEM_SPRITE:
        if (exact || item->direction >= 0) {
            render_sprite_facing(r, item->sprite, at.x, at.y, item->direction, camera);
        } else {
            render_sprite_mirrored(r, item->sprite, at.x, at.y, camera);
        }
        break;
    case ITEM_BEHIND:
        render_sprite_behind(r, item->sprite, at.x, at.y, item->x2, item->y2, camera);
        break;
    case ITEM_FILL:
        render_fill_scrolled(r, at.x, at.y, at.x2, at.y2, item->color, camera);
        break;
    default: {
        const picture_text_t *text = &p->texts[item->text];
        render_characters(r, text->font, item->x, item->y, text->characters, text->length);
        break;
    }
    }
}

static item_place_t place_of(const picture_item_t *item)
{
    item_place_t at;

    at.x = item->x;
    at.y = item->y;
    at.x2 = item->x2;
    at.y2 = item->y2;
    return at;
}

void picture_draw(const picture_t *p, renderer_t *r)
{
    draw_background(p, r, p->camera);

    for (int i = 0; i < p->count; i++) {
        draw_item(p, i, r, p->camera, place_of(&p->items[i]), true);
    }
}

/* ---- slides ---- */

/* Equal moves give equal results, so a sprite that moves with the camera stands still on the screen. */
static int between(int from, int to, int progress)
{
    return to + (from - to) * (SLIDE_END - progress) / SLIDE_END;
}

static int find_item(const picture_t *p, uint32_t id)
{
    for (int i = 0; i < p->count; i++) {
        if (p->items[i].id == id) {
            return i;
        }
    }

    return -1;
}

static bool is_jump(int from, int to)
{
    return abs(from - to) > MAX_SLIDE_PIXELS;
}

static void start_at(slide_t *s, int i, item_place_t at)
{
    s->from_x[i] = (int16_t)at.x;
    s->from_y[i] = (int16_t)at.y;
    s->from_x2[i] = (int16_t)at.x2;
    s->from_y2[i] = (int16_t)at.y2;
}

void slide_stay(slide_t *s, const picture_t *p)
{
    s->to = *p;
    s->from_camera = p->camera;

    for (int i = 0; i < p->count; i++) {
        start_at(s, i, place_of(&p->items[i]));
    }
}

bool slide_goes_to(const slide_t *s, const picture_t *p)
{
    const picture_t *to = &s->to;

    if (to->set != p->set || to->camera.x != p->camera.x || to->camera.y != p->camera.y || to->count != p->count) {
        return false;
    }

    for (int i = 0; i < to->count; i++) {
        const picture_item_t *a = &to->items[i];
        const picture_item_t *b = &p->items[i];

        if (a->id != b->id || a->x != b->x || a->y != b->y || a->x2 != b->x2 || a->y2 != b->y2 ||
            a->origin_x != b->origin_x || a->origin_y != b->origin_y) {
            return false;
        }
    }

    return true;
}

static item_place_t place_at(const slide_t *s, int i, int progress)
{
    const picture_item_t *item = &s->to.items[i];
    item_place_t at;

    at.x = between(s->from_x[i], item->x, progress);
    at.y = between(s->from_y[i], item->y, progress);
    at.x2 = between(s->from_x2[i], item->x2, progress);
    at.y2 = between(s->from_y2[i], item->y2, progress);
    return at;
}

/* The same place, seen from the item's new origin. */
static item_place_t moved_origin(item_place_t at, const picture_item_t *before, const picture_item_t *now)
{
    int dx = (int16_t)(now->origin_x - before->origin_x);
    int dy = (int16_t)(now->origin_y - before->origin_y);

    at.x += dx;
    at.y += dy;

    if (now->kind == ITEM_FILL) {
        at.x2 += dx;
        at.y2 += dy;
    }

    return at;
}

static bool is_move(item_place_t from, const picture_item_t *to)
{
    if (is_jump(from.x, to->x) || is_jump(from.y, to->y)) {
        return false;
    }

    return to->kind != ITEM_FILL || (!is_jump(from.x2, to->x2) && !is_jump(from.y2, to->y2));
}

void slide_turn(slide_t *s, int progress, const picture_t *current, const picture_t *next)
{
    static slide_t shown; /* what is on the screen now */

    assert(progress >= 0 && progress <= SLIDE_END);
    shown = *s;
    slide_stay(s, next);

    if (current->set != next->set || is_jump(current->camera.x, next->camera.x) ||
        is_jump(current->camera.y, next->camera.y)) {
        return; /* a cut */
    }

    s->from_camera.x = between(shown.from_camera.x, shown.to.camera.x, progress);
    s->from_camera.y = between(shown.from_camera.y, shown.to.camera.y, progress);

    for (int i = 0; i < next->count; i++) {
        const picture_item_t *item = &next->items[i];
        int before = item->id != 0 ? find_item(current, item->id) : -1;

        if (before < 0) {
            continue;
        }

        item_place_t from = moved_origin(place_of(&current->items[before]), &current->items[before], item);

        if (!is_move(from, item)) {
            continue;
        }

        int at = find_item(&shown.to, item->id);

        if (at >= 0) { /* else it was about to vanish, and now is not: from its place in "current" */
            from = moved_origin(place_at(&shown, at, progress), &shown.to.items[at], item);
        }

        start_at(s, i, from);
    }
}

void slide_draw(const slide_t *s, renderer_t *r, int progress)
{
    camera_t camera;

    assert(progress >= 0 && progress <= SLIDE_END);
    camera.x = between(s->from_camera.x, s->to.camera.x, progress);
    camera.y = between(s->from_camera.y, s->to.camera.y, progress);
    draw_background(&s->to, r, camera);

    for (int i = 0; i < s->to.count; i++) {
        draw_item(&s->to, i, r, camera, place_at(s, i, progress), false);
    }
}
