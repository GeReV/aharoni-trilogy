/* What the viewer shows, on the headless host, with the made-up art of tests/skate/tools/make_fixture.py: each tile and
 * glyph there is filled with its own number, so the line of text can be read back from the picture. */
#include <stdio.h>
#include <string.h>

#include "host/headless/host_headless.h"
#include "skate/render/render.h"
#include "skate/viewer/viewer.h"
#include "tests/common/check.h"

enum {
    KEY_ESCAPE = 1,
    KEY_BACKSPACE = 14,
    KEY_B = 48,
    KEY_M = 50,
    KEY_SPACE = 57,
    KEY_UP = 72,
    KEY_PAGE_UP = 73,
    KEY_LEFT = 75,
    KEY_RIGHT = 77,
    KEY_DOWN = 80,
    KEY_PAGE_DOWN = 81,
    LINE_LENGTH = SCREEN_W / 8
};

static assets_t *assets;

static int pixel(int x, int y)
{
    return headless_last_pixels()[y * SCREEN_W + x];
}

static void tap(uint8_t key, int times)
{
    for (int i = 0; i < times; i++) {
        headless_push(HOST_EVENT_KEY_DOWN, key, 0);
        headless_push(HOST_EVENT_KEY_UP, key, 0);
    }
}

/* Runs until the keys pushed before are used up, and checks the line at the top. */
static void shows(int map, const char *expected)
{
    char line[LINE_LENGTH + 1];
    int length = LINE_LENGTH;

    headless_push(HOST_EVENT_KEY_DOWN, KEY_ESCAPE, 1000);
    viewer_run(assets, map);

    for (int i = 0; i < LINE_LENGTH; i++) {
        line[i] = (char)(' ' + pixel(i * 8 + 2, 4));
    }

    while (length > 0 && line[length - 1] == ' ') {
        length--;
    }

    line[length] = '\0';

    if (strcmp(line, expected) != 0) {
        fprintf(stderr, "    \"%s\", not \"%s\"\n", line, expected);
        CHECK(!"the line at the top");
    }
}

static void the_level_its_sprite_and_the_panel(void)
{
    shows(0, "LEVEL 0  X 0 Y 0  SPRITE 7D");
    CHECK(pixel(8, 100) == 6);
    CHECK(pixel(3, 193) == 4);
    CHECK(pixel(157, 94) == 17); /* the sprite is 8x6, in the middle */
    shows(7, "LEVEL 7  X 0 Y 0  SPRITE 7D");
    shows(MAP_INTRO, "INTRO  X 0 Y 0  SPRITE 7D");
}

static void arrows_scroll_within_the_map(void)
{
    tap(KEY_RIGHT, 1);
    shows(0, "LEVEL 0  X 8 Y 0  SPRITE 7D");
    CHECK(pixel(7, 100) == 6 && pixel(8, 100) == 7);
    CHECK(pixel(157, 94) == 17);
    tap(KEY_RIGHT, 5);
    tap(KEY_DOWN, 3);
    shows(0, "LEVEL 0  X 16 Y 0  SPRITE 7D");
    tap(KEY_LEFT, 1);
    tap(KEY_UP, 1);
    shows(0, "LEVEL 0  X 0 Y 0  SPRITE 7D");
    headless_push(HOST_EVENT_KEY_DOWN, KEY_RIGHT, 0); /* held */
    shows(0, "LEVEL 0  X 16 Y 0  SPRITE 7D");
}

static void page_keys_change_the_level(void)
{
    tap(KEY_RIGHT, 1);
    tap(KEY_SPACE, 1);
    tap(KEY_PAGE_UP, 1);
    shows(0, "LEVEL 1  X 0 Y 0  SPRITE 7D");
    tap(KEY_PAGE_UP, 12);
    shows(0, "INTRO  X 0 Y 0  SPRITE 7D");
    tap(KEY_PAGE_DOWN, 12);
    shows(2, "LEVEL 0  X 0 Y 0  SPRITE 7D");
}

static void space_steps_through_the_sprites(void)
{
    tap(KEY_SPACE, 4);
    shows(0, "LEVEL 0  X 0 Y 0  SPRITE 81");
    tap(KEY_SPACE, 5);
    shows(0, "LEVEL 0  X 0 Y 0  SPRITE 00");
    tap(KEY_BACKSPACE, 1);
    shows(0, "LEVEL 0  X 0 Y 0  SPRITE 7C");
    tap(KEY_SPACE, 46);
    shows(6, "LEVEL 6  X 0 Y 0  SPRITE AB");
}

static void m_mirrors_and_b_draws_behind(void)
{
    tap(KEY_M, 1);
    shows(0, "LEVEL 0  X 0 Y 0  SPRITE 7D M");
    CHECK(pixel(166, 94) == 17); /* as the original does: 4 to the right */
    tap(KEY_B, 1);
    shows(0, "LEVEL 0  X 0 Y 0  SPRITE 7D B");
    CHECK(pixel(157, 94) == (157 / 16 + 94 / 16) % 18); /* no backdrop there, so the tile stays */
    tap(KEY_M, 2);
    shows(0, "LEVEL 0  X 0 Y 0  SPRITE 7D");
}

static void closing_the_window_ends_it(void)
{
    headless_push(HOST_EVENT_QUIT, 0, 0);
    viewer_run(assets, 0);
    CHECK(headless_present_count() > 0);
}

int main(void)
{
    char error[512];

    headless_set_time_limit(600000);
    host_set_picture_size(SCREEN_W, SCREEN_H);
    assets = assets_load("fixtures/valid", error, sizeof error);

    if (assets == NULL) {
        fprintf(stderr, "%s\n", error);
        return 1;
    }

    the_level_its_sprite_and_the_panel();
    arrows_scroll_within_the_map();
    page_keys_change_the_level();
    space_steps_through_the_sprites();
    m_mirrors_and_b_draws_behind();
    closing_the_window_ends_it();
    assets_free(assets);
    return check_result();
}
