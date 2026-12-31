#include "isle/game/motion.h"

#include <string.h>

#include "host/host.h"
#include "isle/game/ahead.h"
#include "isle/game/modes.h"
#include "isle/game/pointer.h"

enum {
    PAGE_POLL_MS = 5,
    PAGE_EVERY_MS = 20,
    POINTER_EVERY_MS = 10, /* where nothing else keeps the pace */
    LATE_MS = 40, /* a turn that begins so late still slides from where the last one should have ended */

    /* pages of the canvas */
    ISLAND = 0,
    FINISHED = 1
};

/* Too large for game_t, which is copied at each turn. They mean something only as g->motion says. */
static view_t this_turn, next_turn, between;
static renderer_t canvas;

typedef struct scene {
    int wiped_y, wiped_height;
    moving_sprite_t sprites[MOST_MOVING];
    int count;
} scene_t;

static scene_t last_scene, this_scene;

void motion_set_frame_rate(game_t *g, unsigned fps)
{
    pacer_start(&g->motion.pacer, fps, host_set_frame_rate(fps), host_time_ms());
}

/* ---- presenting ---- */

/* The palette changes from screen to screen: the lightest and the darkest colour of this one. */
static void find_sign_colors(const colors_t *colors, uint8_t *light, uint8_t *dark)
{
    int most = -1, least = 4 * 63;

    for (int i = 0; i < 256; i++) {
        const uint8_t *part = colors->parts[i];
        int sum = part[0] + part[1] + part[2];

        if (sum > most) {
            most = sum;
            *light = (uint8_t)i;
        }

        if (sum < least) {
            least = sum;
            *dark = (uint8_t)i;
        }
    }
}

static void present(game_t *g, const uint8_t *pixels)
{
    static uint8_t with_sign[SCREEN_W * SCREEN_H];
    uint8_t rgb[256][3];

    colors_to_rgb(&g->colors, rgb);

    if (notice_is_shown(&g->notice, host_time_ms())) {
        uint8_t light = 0, dark = 0;

        find_sign_colors(&g->colors, &light, &dark);
        memcpy(with_sign, pixels, sizeof with_sign);
        notice_paint(&g->notice, with_sign, SCREEN_W / 2, light, dark);
        pixels = with_sign;
    }

    host_present(pixels, (const uint8_t(*)[3])rgb);
    g->motion.presented_ms = host_time_ms();
}

void motion_present_page(game_t *g)
{
    g->motion.shown = MOTION_PAGES;
    present(g, render_shown_pixels(&g->renderer));
}

/* ---- an island ---- */

const view_t *motion_shown(const game_t *g)
{
    return g->motion.shown == MOTION_ISLAND ? &between : NULL;
}

static map_place_t dragon_of_view(const view_t *view)
{
    return map_place(view->dragons[OWNER_PLAYER].x[0], view->dragons[OWNER_PLAYER].shadow_y[0]);
}

map_place_t motion_dragon(const game_t *g)
{
    const dragon_t *d = &g->dragons[OWNER_PLAYER];

    return g->motion.shown == MOTION_ISLAND ? dragon_of_view(&between) : map_place(d->x, d->y);
}

map_place_t motion_pointer(const game_t *g)
{
    camera_t camera = g->motion.shown == MOTION_ISLAND ? between.camera : game_camera(g);

    return pointer_shown(g, motion_dragon(g), camera);
}

/* Where the last slide of this kind ended, the next one goes on, so that a late picture does not shift them all. */
static void begin_slide(motion_t *m, uint32_t until_ms)
{
    uint32_t now = host_time_ms();

    m->start_ms = now;
    m->composed = false;

    if (m->shown == m->kind && now - m->end_ms < LATE_MS) {
        m->start_ms = m->end_ms;
        m->composed = m->slides; /* the last picture will do until the next is due */
    }

    m->end_ms = until_ms;
}

void motion_turn_begins(game_t *g, uint32_t until_ms)
{
    motion_t *m = &g->motion;

    pointer_begin_turn(g);
    m->kind = modes_is_improved(g) ? MOTION_ISLAND : MOTION_PAGES;
    m->announced = MOTION_PAGES;
    m->slides = false;

    if (m->kind == MOTION_ISLAND) {
        view_record(g, &this_turn);
        m->slides = modes_is_smooth(g) && ahead_view(g, &next_turn);
    }

    begin_slide(m, until_ms);
}

void motion_turn_changes(game_t *g, uint32_t until_ms)
{
    motion_t *m = &g->motion;

    if (!modes_is_improved(g)) {
        motion_settle(g);
        motion_turn_begins(g, until_ms);
        return;
    }

    if (m->shown != MOTION_ISLAND || between.look.turn != g->turn) {
        motion_turn_begins(g, until_ms); /* there is no picture of this turn yet */
        return;
    }

    /* What comes in from above is added to the order again. */
    memcpy(between.order, this_turn.order, sizeof between.order);
    between.order_count = this_turn.order_count;
    this_turn = between;
    m->slides = modes_is_smooth(g) && ahead_view(g, &next_turn);
    m->start_ms = host_time_ms();
    m->end_ms = until_ms;
    m->composed = false;
}

/* ---- scenes ---- */

void motion_scene(game_t *g, int wiped_y, int wiped_height, const moving_sprite_t *sprites, int count)
{
    last_scene = this_scene;
    this_scene.wiped_y = wiped_y;
    this_scene.wiped_height = wiped_height;
    this_scene.count = count < MOST_MOVING ? count : MOST_MOVING;
    memcpy(this_scene.sprites, sprites, (size_t)this_scene.count * sizeof sprites[0]);
    g->motion.announced = MOTION_SCENE;
}

void motion_landing(game_t *g)
{
    this_turn = next_turn;
    view_record(g, &next_turn);
    g->motion.announced = MOTION_LANDING;
}

static bool has_same_sprites(const scene_t *a, const scene_t *b)
{
    if (a->count != b->count) {
        return false;
    }

    for (int i = 0; i < a->count; i++) {
        if (a->sprites[i].sprite != b->sprites[i].sprite) {
            return false;
        }
    }

    return true;
}

void motion_wait_begins(game_t *g, uint32_t until_ms)
{
    motion_t *m = &g->motion;

    m->kind = modes_is_smooth(g) ? m->announced : MOTION_PAGES;
    m->announced = MOTION_PAGES;
    m->slides = m->kind != MOTION_PAGES && m->shown == m->kind &&
                (m->kind == MOTION_LANDING || has_same_sprites(&last_scene, &this_scene));
    begin_slide(m, until_ms);
}

static int progress_at(const motion_t *m, uint32_t time)
{
    int32_t passed = (int32_t)(time - m->start_ms), length = (int32_t)(m->end_ms - m->start_ms);

    if (passed <= 0) {
        return 0;
    }

    return passed < length ? (int)(passed * SLIDE_END / length) : SLIDE_END;
}

static void compose_island(game_t *g)
{
    const motion_t *m = &g->motion;

    if (m->slides) {
        view_between(&this_turn, &next_turn, progress_at(m, host_time_ms()), &between);
    } else {
        between = m->kind == MOTION_LANDING ? next_turn : this_turn;
    }

    render_set_draw_page(&canvas, ISLAND);
    view_draw(&between, g->assets, &g->images, &canvas);
}

/* The shown page, with the sprites elsewhere. */
static void compose_scene(const game_t *g)
{
    const size_t top = (size_t)this_scene.wiped_y * SCREEN_W;
    int progress = progress_at(&g->motion, host_time_ms());

    memcpy(canvas.pages[FINISHED], render_shown_pixels(&g->renderer), sizeof canvas.pages[FINISHED]);

    if (!g->motion.slides) {
        return;
    }

    memcpy(canvas.pages[FINISHED] + top, g->renderer.pages[PAGE_CLEAN] + top,
           (size_t)this_scene.wiped_height * SCREEN_W);
    render_set_draw_page(&canvas, FINISHED);

    for (int i = 0; i < this_scene.count; i++) {
        const moving_sprite_t *from = &last_scene.sprites[i], *to = &this_scene.sprites[i];

        render_on_screen(&canvas, to->sprite, from->x + (to->x - from->x) * progress / SLIDE_END,
                         from->y + (to->y - from->y) * progress / SLIDE_END);
    }
}

/* The pointer goes on top of a copy, as it moves more often than the rest. The bar is the shown page's. */
static void present_island(game_t *g)
{
    const size_t bar = (size_t)SCREEN_W * VIEW_H;
    motion_t *m = &g->motion;
    map_place_t place = pointer_shown(g, dragon_of_view(&between), between.camera);

    render_copy_rect(&canvas, ISLAND, FINISHED, 0, 0, SCREEN_W, VIEW_H);
    render_set_draw_page(&canvas, FINISHED);

    if (m->kind == MOTION_ISLAND) {
        render_on_map(&canvas, &g->images.map[IMAGE_POINTER + (g->mark_kind & 1)], place.x, place.y, 0, between.camera);
        m->pointer = place;
    }

    memcpy(canvas.pages[FINISHED] + bar, render_shown_pixels(&g->renderer) + bar, sizeof canvas.pages[0] - bar);
    m->shown = m->kind;
    present(g, canvas.pages[FINISHED]);
}

static void compose(game_t *g)
{
    if (g->motion.kind == MOTION_SCENE) {
        compose_scene(g);
    } else {
        compose_island(g);
    }

    g->motion.composed = true;
}

static void present_picture(game_t *g)
{
    if (g->motion.kind == MOTION_SCENE) {
        g->motion.shown = MOTION_SCENE;
        present(g, canvas.pages[FINISHED]);
    } else {
        present_island(g);
    }
}

static bool has_pointer_moved(const game_t *g)
{
    if (g->motion.kind != MOTION_ISLAND) {
        return false;
    }

    map_place_t place = pointer_shown(g, dragon_of_view(&between), between.camera);

    return place.x != g->motion.pointer.x || place.y != g->motion.pointer.y;
}

void motion_round(game_t *g)
{
    motion_t *m = &g->motion;
    uint32_t now = host_time_ms();

    if (m->kind == MOTION_PAGES) {
        if (!m->composed || now - m->presented_ms >= PAGE_EVERY_MS) {
            motion_present_page(g);
            m->composed = true;
        }

        return;
    }

    bool due = pacer_is_due(&m->pacer, now);

    if (due || !m->composed) {
        compose(g);
        present_picture(g);
    } else if (m->pacer.refresh > 0 || (now - m->presented_ms >= POINTER_EVERY_MS && has_pointer_moved(g))) {
        present_picture(g);
    }
}

unsigned motion_sleep_ms(const game_t *g)
{
    return g->motion.kind != MOTION_PAGES ? pacer_sleep_ms(&g->motion.pacer, host_time_ms()) : PAGE_POLL_MS;
}

void motion_settle(game_t *g)
{
    if (g->motion.shown == MOTION_ISLAND) {
        memcpy(g->renderer.pages[g->renderer.shown_page], canvas.pages[FINISHED], (size_t)SCREEN_W * VIEW_H);
    }
}
