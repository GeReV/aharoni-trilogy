/* What the original's assembly does, worked out by hand, on small sprites with a number of its own in each pixel. */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "skate/render/render.h"
#include "tests/common/check.h"

enum {
    W = 8,
    H = 3,
    FIRST = 10, /* the sprite's pixels are 10, 11, ... but the one at HOLE is 0 */
    HOLE = 9
};

static const camera_t origin = {0, 0};
static renderer_t r;
static uint8_t before[SCREEN_W * SCREEN_H];
static uint8_t sprite_pixels[W * H];
static sprite_t sprite;

static int source(int column, int row)
{
    return sprite_pixels[row * W + column];
}

static void start(void)
{
    render_init(&r);

    for (int i = 0; i < W * H; i++) {
        sprite_pixels[i] = (uint8_t)(i == HOLE ? 0 : FIRST + i);
    }

    memset(&sprite, 0, sizeof sprite);
    sprite.view.pixels = sprite_pixels;
    sprite.view.stride = sprite.view.width = W;
    sprite.view.height = H;
    sprite.box_w = W;
    sprite.box_h = H;
    memset(before, COLOR_CLEARED, sizeof before);
}

static void expect_pixel(int x, int y, int color)
{
    if (color != 0) {
        before[y * SCREEN_W + x] = (uint8_t)color;
    }
}

static bool page_is_as_expected(void)
{
    return memcmp(r.pages[0], before, sizeof before) == 0;
}

/* The sprite with its corner at x, y of the screen, cut at the playfield. */
static void expect_sprite(int x, int y)
{
    for (int row = 0; row < H; row++) {
        for (int column = 0; column < W; column++) {
            if (x + column >= 0 && x + column < SCREEN_W && y + row >= 0 && y + row < PLAYFIELD_H) {
                expect_pixel(x + column, y + row, source(column, row));
            }
        }
    }
}

static void sprite_skips_zero(void)
{
    static const camera_t camera = {40, 21};

    start();
    sprite.dx = -3;
    sprite.dy = 5;
    render_sprite(&r, &sprite, 100, 50, camera);
    expect_sprite(57, 34);
    CHECK(page_is_as_expected());
    CHECK(r.pages[0][35 * SCREEN_W + 58] == COLOR_CLEARED); /* the hole */
}

static void sprite_is_cut_at_all_four_edges(void)
{
    static const int places[][2] = {{-3, 10}, {317, 10}, {10, -2}, {10, 190}, {-7, -2}, {319, 191}, {312, 189}, {0, 0}};
    static const int outside[][2] = {{-8, 10}, {320, 10}, {10, -3}, {10, 192}, {-500, -500}, {900, 900}};

    for (size_t i = 0; i < sizeof places / sizeof places[0]; i++) {
        start();
        render_sprite(&r, &sprite, places[i][0], places[i][1], origin);
        expect_sprite(places[i][0], places[i][1]);
        CHECK(page_is_as_expected());
    }

    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; i++) {
        start();
        render_sprite(&r, &sprite, outside[i][0], outside[i][1], origin);
        render_sprite_facing(&r, &sprite, outside[i][0], outside[i][1], -1, origin);
        CHECK(page_is_as_expected());
    }
}

static void mirrored_inside_is_4_to_the_right(void)
{
    static const camera_t camera = {8, 1};

    start();
    render_sprite_facing(&r, &sprite, 108, 51, -1, camera);

    for (int row = 0; row < H; row++) {
        for (int column = 0; column < W; column++) {
            expect_pixel(100 + W + 3 - column, 50 + row, source(column, row));
        }
    }

    CHECK(page_is_as_expected());
}

static void mirrored_flush_right_wraps(void)
{
    start();
    render_sprite_facing(&r, &sprite, 312, 189, -1, origin);

    for (int row = 0; row < H; row++) {
        for (int column = 0; column < 4; column++) {
            expect_pixel(3 - column, 190 + row, source(column, row));
            expect_pixel(319 - column, 189 + row, source(column + 4, row));
        }
    }

    CHECK(page_is_as_expected());
    CHECK(r.pages[0][(size_t)192 * SCREEN_W] == source(3, 2)); /* that is in the panel */
}

static void mirrored_and_cut_is_in_place(void)
{
    static const int places[][2] = {{-3, 10}, {313, 10}, {100, -1}, {100, 190}};

    for (size_t i = 0; i < sizeof places / sizeof places[0]; i++) {
        start();
        render_sprite_facing(&r, &sprite, places[i][0], places[i][1], -128, origin);

        for (int row = 0; row < H; row++) {
            for (int column = 0; column < W; column++) {
                int x = places[i][0] + W - 1 - column, y = places[i][1] + row;

                if (x >= 0 && x < SCREEN_W && y >= 0 && y < PLAYFIELD_H) {
                    expect_pixel(x, y, source(column, row));
                }
            }
        }

        CHECK(page_is_as_expected());
    }
}

static void direction_0_is_not_mirrored(void)
{
    for (int direction = 0; direction <= 1; direction++) {
        start();
        render_sprite_facing(&r, &sprite, 100, 50, direction, origin);
        expect_sprite(100, 50);
        CHECK(page_is_as_expected());
    }
}

/* Every other column of the page is backdrop. */
static void behind_draws_only_on_1(void)
{
    static const int places[][2] = {{100, 50}, {-3, 10}, {315, 10}, {50, -1}, {50, 190}, {312, 189}, {400, 0}, {0, -9}};

    for (size_t i = 0; i < sizeof places / sizeof places[0]; i++) {
        start();

        for (int at = 0; at < SCREEN_W * SCREEN_H; at += 2) {
            r.pages[0][at] = before[at] = COLOR_BACKDROP;
        }

        render_sprite_behind(&r, &sprite, places[i][0], places[i][1], 1, 1, origin);

        for (int row = 0; row < H; row++) {
            for (int column = 0; column < W; column++) {
                int x = places[i][0] + column, y = places[i][1] + row;

                if (x >= 0 && x < SCREEN_W && y >= 0 && y < PLAYFIELD_H && x % 2 == 0) {
                    before[y * SCREEN_W + x] = (uint8_t)source(column, row); /* 0 too */
                }
            }
        }

        CHECK(page_is_as_expected());
    }
}

static void behind_divides_the_camera(void)
{
    static const camera_t camera = {24, 7};

    start();
    memset(r.pages[0], COLOR_BACKDROP, sizeof r.pages[0]);
    sprite.dx = 2;
    sprite.dy = -1;
    render_sprite_behind(&r, &sprite, 100, 50, 5, 4, camera);
    CHECK(r.pages[0][46 * SCREEN_W + 93] == FIRST);
    CHECK(r.pages[0][46 * SCREEN_W + 92] == COLOR_BACKDROP);
    CHECK(r.pages[0][45 * SCREEN_W + 93] == COLOR_BACKDROP);
}

/* ---- maps: 24 x 14 cells of 5 tiles ---- */

enum {
    MAP_W = 24,
    MAP_H = 14,
    TILES = 5
};

static tile_set_t set;
static tile_map_t map;
static uint8_t tile_pixels[TILES][TILE_SIZE * TILE_SIZE];

static void make_map(void)
{
    start();
    memset(&set, 0, sizeof set);
    set.count = TILES;
    map.width = MAP_W;
    map.height = MAP_H;

    for (int t = 0; t < TILES; t++) {
        for (int i = 0; i < TILE_SIZE * TILE_SIZE; i++) {
            tile_pixels[t][i] = (uint8_t)(i * 3 + t * 50);
        }

        set.tiles[t].pixels = tile_pixels[t];
        set.tiles[t].stride = set.tiles[t].width = set.tiles[t].height = TILE_SIZE;
    }

    for (int column = 0; column < MAP_W; column++) {
        for (int row = 0; row < MAP_H; row++) {
            map.cells[column * MAP_H + row] = (uint8_t)((column * 2 + row) % TILES);
        }
    }
}

static void tile_map(void)
{
    static const camera_t cameras[] = {
        {0, 0}, {8, 0}, {8, 5}, {3, 0}, {(MAP_W - 20) * 16, (MAP_H - 12) * 16}, {(MAP_W - 20) * 16 - 1, 31}};

    for (size_t i = 0; i < sizeof cameras / sizeof cameras[0]; i++) {
        make_map();
        render_tile_map(&r, &set, &map, cameras[i]);

        for (int y = 0; y < PLAYFIELD_H; y++) {
            for (int x = 0; x < SCREEN_W; x++) {
                int map_x = cameras[i].x + x, map_y = cameras[i].y + y;
                int tile = map.cells[map_x / 16 * MAP_H + map_y / 16];
                before[y * SCREEN_W + x] = tile_pixels[tile][map_y % 16 * 16 + map_x % 16];
            }
        }

        CHECK(page_is_as_expected());
    }
}

static void animate(void)
{
    /* the view's first cell, and its last */
    static const int views[][4] = {{0, 0, 20, 12}, {2, 1, 22, 13}, {4, 2, 23, 13}, {3, 2, 23, 13}};

    for (size_t i = 0; i < sizeof views / sizeof views[0]; i++) {
        make_map();
        set.attributes[2].anim_base = 3;
        set.attributes[2].anim_count = 2;
        render_animate_tiles(&map, &set, views[i][0], views[i][1], 7);

        for (int column = 0; column < MAP_W; column++) {
            for (int row = 0; row < MAP_H; row++) {
                int tile = (column * 2 + row) % TILES;
                bool seen = column >= views[i][0] && column <= views[i][2] && row >= views[i][1] && row <= views[i][3];
                CHECK(map.cells[column * MAP_H + row] == (seen && tile == 2 ? 3 + 7 % 2 : tile));
            }
        }
    }
}

/* ---- the rest ---- */

static void text(void)
{
    static uint8_t glyph_pixels[GLYPH_COUNT][16];
    static font_t font;

    start();
    font.width = 4;
    font.height = 4;

    for (int g = 0; g < GLYPH_COUNT; g++) {
        memset(glyph_pixels[g], g + 100, sizeof glyph_pixels[g]);
        font.glyphs[g].pixels = glyph_pixels[g];
        font.glyphs[g].stride = font.glyphs[g].width = font.glyphs[g].height = 4;
    }

    render_text(&r, &font, 10, 20, "A\x1F\x9A\x9B ");
    render_text(&r, &font, 312, 40, "BCD");
    render_text(&r, &font, 313, 50, "BCD");

    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++) {
            expect_pixel(10 + x, 20 + y, 133);
            expect_pixel(18 + x, 20 + y, 222);
            expect_pixel(26 + x, 20 + y, 100);
            expect_pixel(312 + x, 40 + y, 134);
            expect_pixel(316 + x, 40 + y, 135);
            expect_pixel(313 + x, 50 + y, 134);
        }
    }

    CHECK(page_is_as_expected());
}

static void expect_box(int x1, int y1, int x2, int y2, int color)
{
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            expect_pixel(x, y, color);
        }
    }
}

static void fill(void)
{
    static const camera_t camera = {16, 4};

    start();
    render_fill(&r, 5, 200, 9, 239, 77);
    expect_box(5, 200, 9, 239, 77);
    render_fill(&r, 20, 3, 20, 3, 78);
    expect_box(20, 3, 20, 3, 78);
    CHECK(page_is_as_expected());

    start();
    render_fill_scrolled(&r, 36, 14, 40, 15, 79, camera);
    expect_box(20, 10, 24, 11, 79);
    render_fill_scrolled(&r, 0, 184, 20, 300, 80, camera);
    expect_box(0, 180, 4, 191, 80);
    render_fill_scrolled(&r, 330, 0, 400, 5, 81, camera);
    expect_box(314, 0, 319, 1, 81);
    render_fill_scrolled(&r, 0, 0, 15, 100, 82, camera);
    render_fill_scrolled(&r, 336, 0, 400, 100, 82, camera);
    CHECK(page_is_as_expected());
}

static void panel_goes_to_both_pages(void)
{
    static uint8_t pixels[SCREEN_W * (SCREEN_H - PLAYFIELD_H)];
    image_view_t panel;

    start();
    memset(pixels, 90, sizeof pixels);
    panel.pixels = pixels;
    panel.stride = panel.width = SCREEN_W;
    panel.height = SCREEN_H - PLAYFIELD_H;
    render_panel(&r, &panel);
    expect_box(0, PLAYFIELD_H, SCREEN_W - 1, SCREEN_H - 1, 90);
    CHECK(page_is_as_expected());
    CHECK(memcmp(r.pages[0], r.pages[1], sizeof r.pages[0]) == 0);
    CHECK(r.draw_page == 0);
}

static void drawing_goes_to_the_draw_page_only(void)
{
    start();
    render_set_draw_page(&r, 1);
    render_put(&r, &sprite.view, 312, 237);
    CHECK(page_is_as_expected());
    CHECK(r.pages[1][237 * SCREEN_W + 312] == FIRST);
    CHECK(render_shown_pixels(&r) == r.pages[0]);
    render_show_page(&r, 1);
    CHECK(render_shown_pixels(&r) == r.pages[1]);
}

/* An edited icon or glyph may be larger than its place: what is off the screen is not drawn. */
static void put_is_cut_to_the_screen(void)
{
    static uint8_t pixels[20 * 40];
    image_view_t large = {pixels, 20, 20, 40};

    memset(pixels, 90, sizeof pixels);
    start();
    render_put(&r, &large, 310, 204);
    expect_box(310, 204, SCREEN_W - 1, SCREEN_H - 1, 90);
    CHECK(page_is_as_expected());

    start();
    render_put(&r, &large, -15, -30);
    expect_box(0, 0, 4, 9, 90);
    CHECK(page_is_as_expected());

    start();
    render_put(&r, &large, SCREEN_W, 0);
    render_put(&r, &large, 0, SCREEN_H);
    render_put(&r, &large, -20, 0);
    CHECK(page_is_as_expected());
}

int main(void)
{
    sprite_skips_zero();
    sprite_is_cut_at_all_four_edges();
    mirrored_inside_is_4_to_the_right();
    mirrored_flush_right_wraps();
    mirrored_and_cut_is_in_place();
    direction_0_is_not_mirrored();
    behind_draws_only_on_1();
    behind_divides_the_camera();
    tile_map();
    animate();
    text();
    fill();
    panel_goes_to_both_pages();
    drawing_goes_to_the_draw_page_only();
    put_is_cut_to_the_screen();
    return check_result();
}
