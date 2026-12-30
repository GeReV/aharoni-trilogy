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
    g->motion.shown = false;
    present(g, render_shown_pixels(&g->renderer));
}

/* ---- an island ---- */

const view_t *motion_shown(const game_t *g)
{
    return g->motion.shown ? &between : NULL;
}

static map_place_t dragon_of_view(const view_t *view)
{
    map_place_t place = {view->dragons[OWNER_PLAYER].x[0], view->dragons[OWNER_PLAYER].shadow_y[0]};

    return place;
}

map_place_t motion_dragon(const game_t *g)
{
    map_place_t place = {g->dragons[OWNER_PLAYER].x, g->dragons[OWNER_PLAYER].y};

    return g->motion.shown ? dragon_of_view(&between) : place;
}

void motion_turn_begins(game_t *g, uint32_t until_ms)
{
    motion_t *m = &g->motion;
    uint32_t now = host_time_ms();

    pointer_begin_turn(g);
    m->island = modes_is_improved(g);
    m->composed = false;

    if (!m->island) {
        return;
    }

    view_record(g, &this_turn);
    m->slides = modes_is_smooth(g) && ahead_view(g, &next_turn);
    m->start_ms = now;

    if (m->shown && now - m->end_ms < LATE_MS) {
        m->start_ms = m->end_ms;
        m->composed = m->slides; /* the last picture will do until the next is due */
    }

    m->end_ms = until_ms;
}

static int progress_at(const motion_t *m, uint32_t time)
{
    int32_t passed = (int32_t)(time - m->start_ms), length = (int32_t)(m->end_ms - m->start_ms);

    if (!m->slides || passed <= 0) {
        return 0;
    }

    return passed < length ? (int)(passed * SLIDE_END / length) : SLIDE_END;
}

static void compose(game_t *g)
{
    motion_t *m = &g->motion;

    if (m->slides) {
        view_between(&this_turn, &next_turn, progress_at(m, host_time_ms()), &between);
    } else {
        between = this_turn;
    }

    render_set_draw_page(&canvas, ISLAND);
    view_draw(&between, g->assets, &g->images, &canvas);
    m->composed = true;
}

/* The pointer goes on top of a copy, as it moves more often than the rest. The bar is the shown page's. */
static void present_island(game_t *g)
{
    const size_t bar = (size_t)SCREEN_W * VIEW_H;
    motion_t *m = &g->motion;
    map_place_t place = pointer_shown(g, dragon_of_view(&between));

    render_copy_rect(&canvas, ISLAND, FINISHED, 0, 0, SCREEN_W, VIEW_H);
    render_set_draw_page(&canvas, FINISHED);
    render_on_map(&canvas, &g->images.map[IMAGE_POINTER + (g->mark_kind & 1)], place.x, place.y, 0, between.camera);
    memcpy(canvas.pages[FINISHED] + bar, render_shown_pixels(&g->renderer) + bar, sizeof canvas.pages[0] - bar);
    m->shown = true;
    m->pointer = place;
    present(g, canvas.pages[FINISHED]);
}

static bool has_pointer_moved(const game_t *g)
{
    map_place_t place = pointer_shown(g, dragon_of_view(&between));

    return place.x != g->motion.pointer.x || place.y != g->motion.pointer.y;
}

void motion_round(game_t *g)
{
    motion_t *m = &g->motion;
    uint32_t now = host_time_ms();

    if (!m->island) {
        if (!m->composed || now - m->presented_ms >= PAGE_EVERY_MS) {
            motion_present_page(g);
            m->composed = true;
        }

        return;
    }

    bool due = pacer_is_due(&m->pacer, now);

    if (due || !m->composed) {
        compose(g);
        present_island(g);
    } else if (m->pacer.refresh > 0 || (now - m->presented_ms >= POINTER_EVERY_MS && has_pointer_moved(g))) {
        present_island(g);
    }
}

unsigned motion_sleep_ms(const game_t *g)
{
    return g->motion.island ? pacer_sleep_ms(&g->motion.pacer, host_time_ms()) : PAGE_POLL_MS;
}

void motion_settle(game_t *g)
{
    if (g->motion.shown) {
        memcpy(g->renderer.pages[g->renderer.shown_page], canvas.pages[FINISHED], (size_t)SCREEN_W * VIEW_H);
    }
}
