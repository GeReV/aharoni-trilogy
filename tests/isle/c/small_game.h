/* small_game.h: a game with made-up art, on the headless host. Picture n is 16x16 in colour n % 200 + 20, a letter is 8x8 in
 * the colour of its code, and the tiles have the grounds of land. */
#ifndef ISLE_SMALL_GAME_H
#define ISLE_SMALL_GAME_H

#include "common/pacer.h"
#include "host/headless/host_headless.h"
#include "isle/game/game.h"
#include "isle/game/motion.h"
#include "tests/common/check.h"

static game_t g;
static driver_t small_driver;
static assets_t small_assets;
static uint8_t small_squares[256][256];

static image_view_t small_square(int color, int width, int height)
{
    image_view_t view = {small_squares[color], width, width, height};

    return view;
}

static void small_game_start(bool with_mouse)
{
    host_event_t event;

    memset(&g, 0, sizeof g);

    for (int i = 0; i < 256; i++) {
        memset(small_squares[i], i, sizeof small_squares[i]);
    }

    small_assets.font.width = small_assets.font.height = 8;

    for (int i = 0; i < GLYPH_COUNT; i++) {
        small_assets.font.glyphs[i] = small_square(' ' + i, 8, 8);
    }

    for (int i = 0; i < IMAGE_COUNT; i++) {
        g.images.map[i].view = small_square(i % 200 + 20, 16, 16);
        g.images.map[i].box_w = g.images.map[i].box_h = 16;
    }

    for (int i = 4; i < 8; i++) { /* the edge of a scroll */
        g.images.map[i].view.width = 8;
    }

    g.assets = &small_assets;
    g.game_speed = 1;
    g.modes.original = true; /* a test of the improved game says so */
    g.modes.fps = DEFAULT_FPS;
    keys_init(&g.keys);
    mouse_init(&g.mouse, with_mouse, false);
    render_init(&g.renderer);
    colors_init(&g.colors);
    sound_init(&g.sound, &small_driver, NULL, DEVICE_ADLIB, NULL, NULL);
    host_set_picture_size(SCREEN_W, SCREEN_H);
    headless_set_refresh_rate(0);
    motion_set_frame_rate(&g, DEFAULT_FPS);
    headless_set_mouse(with_mouse);
    host_set_mouse_mode(HOST_MOUSE_OFF);

    headless_advance(10000); /* nothing is left from the test before */

    while (host_poll_event(&event)) {
    }

    headless_set_time_limit(host_time_ms() + 600000);
}

#endif
