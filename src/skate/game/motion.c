#include "skate/game/motion.h"

#include <string.h>

#include "host/host.h"
#include "skate/game/ahead.h"
#include "skate/game/quick.h"

enum {
    MIN_SLIDE_MS = 50, /* a late key must not make anything jump; the slide then runs on past the update */
    SIGN_COLOR = 15,   /* white and black: nothing changes these two colours but the fades */
    SIGN_EDGE_COLOR = 0
};

/* Pictures between two updates, on its draw page. */
static renderer_t canvas;

bool motion_is_smooth(const game_t *g)
{
    return g->smooth && !g->original;
}

bool motion_is_drawing(const game_t *g)
{
    return motion_is_smooth(g) || (g->in_level && quick_is_on(g));
}

void motion_set_frame_rate(game_t *g, unsigned fps)
{
    pacer_start(&g->motion.pacer, fps, host_set_frame_rate(fps), host_time_ms());
}

/* With the sign of the mode keys, if there is one. */
static void present(const game_t *g, const uint8_t *pixels)
{
    static uint8_t with_sign[SCREEN_W * SCREEN_H];
    uint8_t rgb[256][3];

    colors_to_rgb(&g->colors, rgb);

    if (notice_is_shown(&g->notice, host_time_ms())) {
        memcpy(with_sign, pixels, sizeof with_sign);
        notice_paint(&g->notice, with_sign, SCREEN_W / 2, SIGN_COLOR, SIGN_EDGE_COLOR);
        pixels = with_sign;
    }

    host_present(pixels, rgb);
}

/* What was drawn between two updates, with the panel of the shown page. */
static const uint8_t *canvas_pixels(const game_t *g)
{
    const size_t panel = (size_t)SCREEN_W * PLAYFIELD_H;

    memcpy(canvas.pages[0] + panel, render_shown_pixels(&g->renderer) + panel, sizeof canvas.pages[0] - panel);
    return canvas.pages[0];
}

void motion_show_page(game_t *g)
{
    g->motion.active = false;
    g->motion.holds_level = false;
    present(g, render_shown_pixels(&g->renderer));
}

void motion_hold(game_t *g)
{
    if (g->motion.holds_level) {
        g->motion.active = false;
        present(g, canvas_pixels(g));
    } else {
        motion_show_page(g);
    }
}

static int progress_at(const motion_t *m, uint32_t time)
{
    int32_t passed = (int32_t)(time - m->start_ms);
    int32_t length = (int32_t)(m->end_ms - m->start_ms);

    if (passed <= 0) {
        return 0;
    }

    return passed < length ? (int)(passed * SLIDE_END / length) : SLIDE_END;
}

/* Without smooth motion everything stands where the last update drew it. */
static void stand_still(game_t *g, uint32_t time)
{
    motion_t *m = &g->motion;

    m->active = picture_count(&g->pictures) != 0;

    if (m->active) {
        slide_stay(&m->slide, picture_finished(&g->pictures, 0));
        m->start_ms = m->end_ms = time;
        m->composed = false;
    }
}

/* Turns everything towards where it will be next, from where it is on the screen at this time. */
static void aim(game_t *g, uint32_t time)
{
    static picture_t goal; /* with the skater where the steps have them, if they move them */
    motion_t *m = &g->motion;

    if (picture_count(&g->pictures) == 0) {
        m->active = false;
        return;
    }

    const picture_t *newest = picture_finished(&g->pictures, 0);
    const picture_t *current = newest;
    const picture_t *next = newest;

    if (g->in_level) {
        const picture_t *ahead = ahead_picture(g);

        if (ahead != NULL) {
            next = ahead;
        }
    } else if (picture_count(&g->pictures) == 2) {
        current = picture_finished(&g->pictures, 1);
    }

    if (!m->active) {
        slide_stay(&m->slide, newest); /* what the screen shows already */
        m->start_ms = m->end_ms = time;
        m->active = true;
        m->composed = false;
    }

    goal = *next;
    quick_place_in_slide(g, &m->slide, time);
    quick_place_in(g, &goal, time);

    if (slide_goes_to(&m->slide, &goal)) {
        m->slide.to = goal; /* the same places, perhaps other sprites: slide on undisturbed */
        return;
    }

    slide_turn(&m->slide, progress_at(m, time), current, &goal);
    m->start_ms = time;
    m->end_ms = time + MIN_SLIDE_MS;

    if ((int32_t)(m->until_ms - m->end_ms) > 0) {
        m->end_ms = m->until_ms;
    }
}

void motion_wait_begins(game_t *g, uint32_t until_ms)
{
    g->motion.until_ms = until_ms;
}

void motion_update_done(game_t *g, uint32_t from_ms)
{
    motion_t *m = &g->motion;
    uint32_t time = host_time_ms();

    if (picture_count(&g->pictures) == 1) {
        m->active = m->holds_level = false; /* after a cut: nothing on the screen belongs to this picture */
    }

    if (m->active && (int32_t)(from_ms - m->start_ms) >= 0) {
        time = from_ms; /* slides join where the wait should have begun, so a late picture does not shift them */
    }

    if (motion_is_smooth(g)) {
        aim(g, time);
    } else {
        stand_still(g, time);
    }
}

void motion_keys_changed(game_t *g)
{
    if (g->motion.active && motion_is_smooth(g)) {
        aim(g, host_time_ms());
    }
}

static const uint8_t *picture_now(game_t *g)
{
    motion_t *m = &g->motion;
    const uint8_t *page = render_shown_pixels(&g->renderer);

    if (!m->active) { /* it was just switched on */
        if (motion_is_smooth(g)) {
            aim(g, host_time_ms());
        } else {
            stand_still(g, host_time_ms());
        }
    }

    if (!m->active) {
        m->holds_level = false;
        return page;
    }

    quick_place_in_slide(g, &m->slide, host_time_ms());
    slide_draw(&m->slide, &canvas, progress_at(m, host_time_ms()));
    m->composed = true;
    m->holds_level = g->in_level;
    return canvas_pixels(g);
}

void motion_round(game_t *g)
{
    pacer_t *pacer = &g->motion.pacer;

    if (pacer_is_due(pacer, host_time_ms())) {
        present(g, picture_now(g));
    } else if (pacer->refresh > 0) {
        bool again = g->motion.active && g->motion.composed;
        present(g, again ? canvas.pages[0] : render_shown_pixels(&g->renderer));
    }

    host_sleep_ms(pacer_sleep_ms(pacer, host_time_ms()));
}
