/* What the viewer shows, on the headless host, with the made-up art of tests/isle/tools/make_fixture.py: a picture is 16x16
 * with colour n at n % 16, n / 16, and a tile or glyph is filled with its number, so the line of text can be read back. */
#include <stdio.h>
#include <string.h>

#include "host/headless/host_headless.h"
#include "isle/render/images.h"
#include "isle/render/render.h"
#include "isle/viewer/viewer.h"
#include "tests/common/check.h"

enum {
    KEY_ESCAPE = 1,
    KEY_BACKSPACE = 14,
    KEY_R = 19,
    KEY_T = 20,
    KEY_C = 46,
    KEY_M = 50,
    KEY_SPACE = 57,
    KEY_UP = 72,
    KEY_PAGE_UP = 73,
    KEY_LEFT = 75,
    KEY_RIGHT = 77,
    KEY_DOWN = 80,
    KEY_PAGE_DOWN = 81,
    LINE_LENGTH = SCREEN_W / 8,
    PICTURE_X = 152, /* 16x16 in the middle of the view */
    PICTURE_Y = 88,
    LIGHT = 0x4D, /* the light shade of the flag in the art */
    SKY_TOP = 79
};

static assets_t *assets;

static int pixel(int x, int y)
{
    return headless_last_pixels()[y * SCREEN_W + x];
}

/* What the picture in the middle has where the art has this colour. */
static int picture_color(int color)
{
    return pixel(PICTURE_X + color % 16, PICTURE_Y + color / 16);
}

static bool color_is(int index, int r, int g, int b)
{
    const uint8_t *rgb = headless_last_rgb()[index];

    return rgb[0] == r * 255 / 63 && rgb[1] == g * 255 / 63 && rgb[2] == b * 255 / 63;
}

/* Whether the skin of this side is the scheme's. */
static bool has_skin(int side, int scheme)
{
    colors_t colors;
    uint8_t rgb[256][3];
    int first = side == 0 ? 0xE9 : 0xFC;

    colors_init(&colors);
    colors_set_side(&colors, side, scheme);
    colors_to_rgb(&colors, rgb);
    return memcmp(headless_last_rgb()[first], rgb[first], sizeof rgb[0] * 4) == 0;
}

static void tap(uint8_t key, int times)
{
    for (int i = 0; i < times; i++) {
        headless_push(HOST_EVENT_KEY_DOWN, key, 0);
        headless_push(HOST_EVENT_KEY_UP, key, 0);
    }
}

/* Runs until the keys pushed before are used up, and checks the line at the top. */
static void shows(int island, const char *expected)
{
    char line[LINE_LENGTH + 1];
    int length = LINE_LENGTH;

    headless_push(HOST_EVENT_KEY_DOWN, KEY_ESCAPE, 1000);
    CHECK(viewer_run(assets, island));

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

static void the_island_its_objects_the_picture_and_the_bar(void)
{
    shows(1, "ISLAND 1  X 0 Y 0  PICTURE 118");
    CHECK(pixel(20, 100) == 1 + 6);
    CHECK(picture_color(0x95) == 0x95 && picture_color(LIGHT) == color_shades[0][0]);
    CHECK(pixel(200 + 5, 90 + 9) == 0x95); /* the second object */
    CHECK(pixel(3, VIEW_H + 1) == 0x13);
    CHECK(pixel(3, VIEW_H + 20) == 0);
    shows(10, "ISLAND 10  X 0 Y 0  PICTURE 118");
    CHECK(picture_color(LIGHT) == color_shades[4][0]);
}

static void arrows_scroll_within_the_map(void)
{
    tap(KEY_RIGHT, 1);
    tap(KEY_DOWN, 2);
    shows(1, "ISLAND 1  X 8 Y 16  PICTURE 118");
    CHECK(pixel(7, 100) == 7 && pixel(8, 100) == 8);
    tap(KEY_RIGHT, 100);
    tap(KEY_DOWN, 100);
    shows(1, "ISLAND 1  X 480 Y 608  PICTURE 118");
    tap(KEY_RIGHT, 1);
    tap(KEY_DOWN, 1);
    tap(KEY_LEFT, 2);
    tap(KEY_UP, 2);
    shows(1, "ISLAND 1  X 0 Y 0  PICTURE 118");
}

/* The clock of the headless host moves only when the viewer waits. */
static void a_held_arrow_goes_on(void)
{
    headless_push(HOST_EVENT_KEY_DOWN, KEY_RIGHT, 0);
    shows(1, "ISLAND 1  X 208 Y 0  PICTURE 118"); /* 1 step at once, and 25 in the second before Esc */
}

static void page_keys_change_the_island(void)
{
    tap(KEY_RIGHT, 1);
    tap(KEY_SPACE, 1);
    tap(KEY_PAGE_UP, 1);
    shows(1, "ISLAND 2  X 0 Y 0  PICTURE 119");
    tap(KEY_PAGE_UP, 12);
    shows(1, "ISLAND 10  X 0 Y 0  PICTURE 118");
    tap(KEY_PAGE_DOWN, 12);
    shows(3, "ISLAND 1  X 0 Y 0  PICTURE 118");
}

static void space_steps_through_the_pictures(void)
{
    tap(KEY_BACKSPACE, 118);
    shows(1, "ISLAND 1  X 0 Y 0  PICTURE 0");
    tap(KEY_BACKSPACE, 119);
    shows(1, "ISLAND 1  X 0 Y 0  BAR 92");
    tap(KEY_BACKSPACE, 119);
    tap(KEY_SPACE, 1);
    shows(1, "ISLAND 1  X 0 Y 0  PICTURE 0");
    tap(KEY_SPACE, 829 - 118);
    shows(1, "ISLAND 1  X 0 Y 0  PICTURE 829");
    tap(KEY_SPACE, 829 - 118 + 1 + 64);
    shows(1, "ISLAND 1  X 0 Y 0  EXTRA 64");
    tap(KEY_SPACE, 829 - 118 + 1 + 65);
    shows(1, "ISLAND 1  X 0 Y 0  NEW GAME 90");
    tap(KEY_SPACE, 829 - 118 + 1 + 65 + 6);
    shows(1, "ISLAND 1  X 0 Y 0  TITLE 90");
}

/* extra: 0 to 64, then 65 to 70 the new game's, 71 to 75 the title's, 76 to 78 the bar's */
static void shows_extra(int extra, const char *line, bool on_the_sky)
{
    tap(KEY_SPACE, 829 - 118 + 1 + extra);
    shows(1, line);
    CHECK(pixel(0, 20) == (on_the_sky ? SKY_TOP - 10 : 1)); /* tile 1 of the map */
    CHECK(pixel(319, 127) == (on_the_sky ? SKY_TOP - 63 : 19 + 7));
    CHECK(pixel(319, 128) == (on_the_sky ? 0 : 19 + 8));
    CHECK(pixel(3, VIEW_H + 1) == (on_the_sky ? 0 : 0x13));
    CHECK(color_is(16, 0, on_the_sky ? 63 : 0, on_the_sky ? 63 : 0));
    CHECK(picture_color(0x95) == 0x95);
}

static void pictures_of_story_screens_are_on_the_sky(void)
{
    shows_extra(0, "ISLAND 1  X 0 Y 0  EXTRA 0", true);
    shows_extra(1, "ISLAND 1  X 0 Y 0  EXTRA 1", false);
    shows_extra(2, "ISLAND 1  X 0 Y 0  EXTRA 2", false);
    shows_extra(3, "ISLAND 1  X 0 Y 0  EXTRA 3", true);
    shows_extra(11, "ISLAND 1  X 0 Y 0  EXTRA 11", true);
    shows_extra(12, "ISLAND 1  X 0 Y 0  EXTRA 12", false);
    shows_extra(70, "ISLAND 1  X 0 Y 0  NEW GAME 95", false);
    shows_extra(71, "ISLAND 1  X 0 Y 0  TITLE 90", true);
    shows_extra(75, "ISLAND 1  X 0 Y 0  TITLE 94", true);
    shows_extra(76, "ISLAND 1  X 0 Y 0  BAR 90", false);
}

static void m_mirrors(void)
{
    tap(KEY_M, 1);
    shows(1, "ISLAND 1  X 0 Y 0  PICTURE 118 M");
    CHECK(pixel(PICTURE_X + 15 - 5, PICTURE_Y + 9) == 0x95);
    tap(KEY_M, 2);
    shows(1, "ISLAND 1  X 0 Y 0  PICTURE 118");
}

static void c_changes_the_computers_flag(void)
{
    static const int flags[ISLAND_COUNT] = {1, 2, 2, 2, 3, 3, 4, 4, 4, 3};

    for (int i = 0; i < ISLAND_COUNT; i++) {
        char line[LINE_LENGTH + 1];
        snprintf(line, sizeof line, "ISLAND %d  X 0 Y 0  PICTURE 296", i + 1);
        tap(KEY_SPACE, SIDE_IMAGES);
        shows(i + 1, line);
        CHECK(picture_color(LIGHT) == color_shades[flags[i]][0]);
    }

    tap(KEY_SPACE, SIDE_IMAGES);
    tap(KEY_C, 1);
    shows(1, "ISLAND 1  X 0 Y 0  PICTURE 296");
    CHECK(picture_color(LIGHT) == color_shades[2][0]);
    tap(KEY_SPACE, SIDE_IMAGES);
    tap(KEY_C, 4);
    shows(1, "ISLAND 1  X 0 Y 0  PICTURE 296");
    CHECK(picture_color(LIGHT) == color_shades[0][0]);
    tap(KEY_C, 1);
    shows(1, "ISLAND 1  X 0 Y 0  PICTURE 118");
    CHECK(picture_color(LIGHT) == color_shades[0][0]); /* the player's stays */
}

static void r_changes_the_computers_skin(void)
{
    static const int skins[ISLAND_COUNT] = {0, 1, 1, 1, 0, 0, 2, 2, 2, 1};

    for (int i = 0; i < ISLAND_COUNT; i++) {
        headless_push(HOST_EVENT_KEY_DOWN, KEY_ESCAPE, 1000);
        CHECK(viewer_run(assets, i + 1));
        CHECK(has_skin(0, 0) && has_skin(1, skins[i]));
    }

    tap(KEY_R, 1);
    shows(1, "ISLAND 1  X 0 Y 0  PICTURE 118");
    CHECK(has_skin(0, 0) && has_skin(1, 1));
    tap(KEY_R, 4);
    shows(2, "ISLAND 2  X 0 Y 0  PICTURE 118");
    CHECK(has_skin(1, 0));
}

static void t_shows_the_characters(void)
{
    tap(KEY_T, 1);
    shows(1, "ISLAND 1  X 0 Y 0  PICTURE 118");

    for (int i = 0; i < GLYPH_COUNT; i++) {
        CHECK(pixel(32 + i % 32 * 8, VIEW_H + 8 + i / 32 * 8) == i);
    }

    CHECK(pixel(3, VIEW_H + 1) == 0);
    tap(KEY_T, 2);
    shows(1, "ISLAND 1  X 0 Y 0  PICTURE 118");
    CHECK(pixel(3, VIEW_H + 1) == 0x13);
}

static void closing_the_window_ends_it(void)
{
    int before = headless_present_count();

    headless_push(HOST_EVENT_QUIT, 0, 0);
    CHECK(viewer_run(assets, 1));
    CHECK(headless_present_count() > before);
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

    the_island_its_objects_the_picture_and_the_bar();
    arrows_scroll_within_the_map();
    a_held_arrow_goes_on();
    page_keys_change_the_island();
    space_steps_through_the_pictures();
    pictures_of_story_screens_are_on_the_sky();
    m_mirrors();
    c_changes_the_computers_flag();
    r_changes_the_computers_skin();
    t_shows_the_characters();
    closing_the_window_ends_it();
    assets_free(assets);
    return check_result();
}
