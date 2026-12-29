/* What the original's assembly does, worked out by hand, on small sprites with a number of its own in each pixel. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "isle/render/render.h"
#include "tests/common/check.h"

enum {
    W = 8,
    H = 3,
    FIRST = 10, /* the sprite's pixels are 10, 11, ... but the one at HOLE is 0 */
    HOLE = 9,
    UNTOUCHED = 1,
    COLUMNS = 75, /* a map that fills tile_map_t to its end */
    ROWS = 80
};

static const camera_t origin = {0, 0};
static renderer_t r;
static uint8_t expected[SCREEN_W * SCREEN_H];
static uint8_t small_pixels[W * H];
static uint8_t large_pixels[SCREEN_W * SCREEN_H];
static sprite_t small, large;

static void make_sprite(sprite_t *sprite, uint8_t *pixels, int width, int height)
{
    for (int i = 0; i < width * height; i++) {
        pixels[i] = (uint8_t)(i % 200 == HOLE ? 0 : FIRST + i % 200);
    }

    memset(sprite, 0, sizeof *sprite);
    sprite->view.pixels = pixels;
    sprite->view.stride = sprite->view.width = width;
    sprite->view.height = height;
}

static void start(void)
{
    render_init(&r);
    memset(r.pages, UNTOUCHED, sizeof r.pages);
    memset(expected, UNTOUCHED, sizeof expected);
    make_sprite(&small, small_pixels, W, H);
    make_sprite(&large, large_pixels, SCREEN_W, SCREEN_H);
}

static bool page_is_as_expected(void)
{
    return memcmp(r.pages[0], expected, sizeof expected) == 0;
}

/* The picture with its corner at x, y of the screen, cut at the right and at this height. */
static void expect(const image_view_t *view, int x, int y, bool mirrored, int height)
{
    for (int row = 0; row < view->height; row++) {
        for (int column = 0; column < view->width; column++) {
            int to_x = mirrored ? x + view->width - 1 - column : x + column;
            uint8_t color = view->pixels[row * view->stride + column];

            if (color != 0 && to_x >= 0 && to_x < SCREEN_W && y + row >= 0 && y + row < height) {
                expected[(y + row) * SCREEN_W + to_x] = color;
            }
        }
    }
}

static void expect_box(int x1, int y1, int x2, int y2, uint8_t color)
{
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            expected[y * SCREEN_W + x] = color;
        }
    }
}

static void starts_empty(void)
{
    memset(&r, 7, sizeof r);
    render_init(&r);
    memset(expected, 0, sizeof expected);
    CHECK(r.draw_page == 0 && r.shown_page == 0);

    for (int i = 0; i < PAGE_COUNT; i++) {
        CHECK(memcmp(r.pages[i], expected, sizeof expected) == 0);
    }
}

static void sprite_skips_zero(void)
{
    static const camera_t camera = {40, 21};

    start();
    small.dx = -3;
    small.dy = 5;
    render_on_map(&r, &small, 100, 50, 0, camera);
    CHECK(r.pages[0][34 * SCREEN_W + 57] == FIRST);
    CHECK(r.pages[0][35 * SCREEN_W + 58] == UNTOUCHED);
    expect(&small.view, 57, 34, false, VIEW_H);
    CHECK(page_is_as_expected());
}

/* Small places around every edge, and some that are outside altogether. */
static const int cut_places[][2] = {
    {-5, 20},
    {SCREEN_W - 2, 20},
    {50, -1},
    {50, VIEW_H - 1},
    {-7, -2},
    {SCREEN_W - 1, VIEW_H - 2},
    {-W, 20},
    {SCREEN_W, 20},
    {50, -H},
    {50, VIEW_H},
    {SCREEN_W + 9, -90},
};

static void on_map_is_cut(int facing)
{
    for (size_t i = 0; i < sizeof cut_places / sizeof cut_places[0]; i++) {
        int x = cut_places[i][0], y = cut_places[i][1];
        start();
        render_on_map(&r, &small, x, y, facing, origin);
        expect(&small.view, x, y, facing < 0, VIEW_H);
        CHECK(page_is_as_expected());
    }

    start();
    render_on_map(&r, &large, -5, -9, facing, origin); /* taller than the view */
    expect(&large.view, -5, -9, facing < 0, VIEW_H);
    CHECK(page_is_as_expected());
    CHECK(r.pages[0][(size_t)VIEW_H * SCREEN_W] == UNTOUCHED);
}

static void on_map_is_cut_at_the_view(void)
{
    on_map_is_cut(0);
}

static void mirrored_is_in_place(void)
{
    start();
    small.dx = 2;
    render_on_map(&r, &small, 100, 50, -1, origin);
    CHECK(r.pages[0][50 * SCREEN_W + 109] == FIRST && r.pages[0][50 * SCREEN_W + 102] == FIRST + W - 1);
    expect(&small.view, 102, 50, true, VIEW_H);
    CHECK(page_is_as_expected());
    on_map_is_cut(-1);
}

static void on_screen_is_cut_at_240(void)
{
    start();
    small.dx = -1;
    small.dy = 2;
    render_on_screen(&r, &small, 200, SCREEN_H - 3);
    render_on_screen(&r, &small, -3, 191);
    render_on_screen(&r, &small, 0, SCREEN_H);
    expect(&small.view, 199, SCREEN_H - 1, false, SCREEN_H);
    expect(&small.view, -4, 193, false, SCREEN_H);
    CHECK(page_is_as_expected());
}

static void put_is_cut_to_the_screen(void)
{
    static const int places[][2] = {{0, 0}, {-5, -5}, {5, 200}, {SCREEN_W, 0}, {0, -SCREEN_H}};

    for (size_t i = 0; i < sizeof places / sizeof places[0]; i++) {
        start();
        render_put(&r, &large.view, places[i][0], places[i][1]);
        expect(&large.view, places[i][0], places[i][1], false, SCREEN_H);
        CHECK(page_is_as_expected());

        start();
        render_put_mirrored(&r, &large.view, places[i][0], places[i][1]);
        expect(&large.view, places[i][0], places[i][1], true, SCREEN_H);
        CHECK(page_is_as_expected());
    }
}

static void centered(void)
{
    start();
    small.dx = 50;
    render_put_centered(&r, &small.view, 160, 230);
    expect(&small.view, 156, 230, false, SCREEN_H);
    CHECK(page_is_as_expected());
}

/* ---- maps ---- */

static tile_set_t tiles;
static uint8_t tile_pixels[4 * TILE_SIZE * TILE_SIZE];
static tile_map_t *map;

/* Four tiles, one of them with 0s. Nothing comes after the map's last cell, so the sanitizers see what is read there. */
static void make_map(void)
{
    for (int i = 0; i < (int)sizeof tile_pixels; i++) {
        tile_pixels[i] = (uint8_t)(i % 251);
    }

    memset(&tiles, 0, sizeof tiles);
    tiles.count = 4;

    for (int i = 0; i < 4; i++) {
        image_view_t *view = &tiles.tiles[i];
        view->pixels = tile_pixels + (size_t)i * TILE_SIZE * TILE_SIZE;
        view->stride = view->width = view->height = TILE_SIZE;
    }

    map = malloc(sizeof *map);

    CHECK(COLUMNS * ROWS == MAX_MAP_CELLS);

    if (map == NULL) {
        exit(1);
    }

    map->width = COLUMNS;
    map->height = ROWS;

    for (int i = 0; i < COLUMNS * ROWS; i++) {
        map->cells[i] = (uint8_t)(i * 7 % 4);
    }
}

static void shows_the_map(void)
{
    static const camera_t places[] = {
        {0, 0}, {8, 0}, {8, 5}, {3, 7}, {COLUMNS * TILE_SIZE - SCREEN_W, ROWS * TILE_SIZE - VIEW_H},
    };

    for (size_t i = 0; i < sizeof places / sizeof places[0]; i++) {
        start();
        render_map(&r, &tiles, map, places[i]);

        for (int y = 0; y < VIEW_H; y++) {
            for (int x = 0; x < SCREEN_W; x++) {
                int map_x = places[i].x + x, map_y = places[i].y + y;
                int tile = map->cells[map_x / TILE_SIZE * ROWS + map_y / TILE_SIZE];
                expected[y * SCREEN_W + x] =
                    tiles.tiles[tile].pixels[map_y % TILE_SIZE * TILE_SIZE + map_x % TILE_SIZE];
            }
        }

        CHECK(page_is_as_expected());
    }
}

/* As the animation of the first tiles leaves it, once the turn is below 0. */
static void a_tile_without_picture_is_black(void)
{
    camera_t corner = {0, 0};
    uint8_t cell = map->cells[1];

    map->cells[1] = 255;
    start();
    render_map(&r, &tiles, map, corner);
    CHECK(r.pages[0][(size_t)TILE_SIZE * SCREEN_W] == 0 &&
          r.pages[0][(size_t)(2 * TILE_SIZE - 1) * SCREEN_W + 15] == 0);
    map->cells[1] = cell;
}

/* Tile 1 is animated: tiles 1 to 3. The cells that change are those of these columns and rows. */
static void animates(int column, int row, int turn, int tile, int last_column, int last_row)
{
    memset(map->cells, 0, (size_t)COLUMNS * ROWS);

    for (int i = 0; i < COLUMNS * ROWS; i += 2) {
        map->cells[i] = 1;
    }

    render_animate_tiles(map, &tiles, column, row, turn);

    for (int i = 0; i < COLUMNS * ROWS; i++) {
        int c = i / ROWS, y = i % ROWS;
        bool inside = c >= column && c <= last_column && y >= row && y <= last_row;
        CHECK(map->cells[i] == (i % 2 != 0 ? 0 : inside ? tile : 1));
    }
}

static void animate(void)
{
    tiles.infos[1].first = 1;
    tiles.infos[1].length = 3;
    animates(0, 0, 2, 2, 20, 12);
    animates(0, 0, 3, 2, 20, 12);
    animates(COLUMNS - 21, ROWS - 13, 4, 3, COLUMNS - 1, ROWS - 1);
    animates(COLUMNS - 20, ROWS - 12, 6 + 4, 3, COLUMNS - 1,
             ROWS - 1); /* the last place of the map: one column and row less */
    tiles.infos[1].first = 5;
    animates(0, 0, -5, 3, 20, 12); /* 5 + (-2) % 3: division goes towards zero, as in Pascal */
    animates(0, 0, -7, 5, 20, 12);
    tiles.infos[1].first = 1;
}

/* ---- boxes and text ---- */

static void fill(void)
{
    start();
    render_fill(&r, 3, 5, 9, 7, 44);
    render_fill(&r, 319, 239, 319, 239, 45);
    render_fill(&r, 20, 5, 19, 7, 46);
    render_fill(&r, 20, 7, 22, 6, 46);
    expect_box(3, 5, 9, 7, 44);
    expect_box(319, 239, 319, 239, 45);
    CHECK(page_is_as_expected());
}

static void outline(void)
{
    start();
    render_outline(&r, 3, 5, 9, 8, 44);
    expect_box(3, 5, 9, 8, 44);
    expect_box(4, 6, 8, 7, UNTOUCHED);
    CHECK(page_is_as_expected());
}

static void one_pixel(void)
{
    start();
    render_pixel(&r, 319, 239, 9);
    expected[239 * SCREEN_W + 319] = 9;
    CHECK(page_is_as_expected());
}

static void round_box(void)
{
    start();
    render_round_box(&r, 10, 20, 6, 5);
    expect_box(10, 21, 15, 23, 0xF7);
    expect_box(11, 20, 14, 24, 0xF7);
    expect_box(11, 21, 14, 23, 0xF6);
    CHECK(r.pages[0][20 * SCREEN_W + 10] == UNTOUCHED && r.pages[0][24 * SCREEN_W + 15] == UNTOUCHED);
    CHECK(page_is_as_expected());
}

static void panel(void)
{
    start();
    render_panel(&r, 10, 20, 9, 8);
    expect_box(10, 20, 18, 27, 0x22);
    expect_box(11, 21, 17, 26, 0x28);
    expect_box(12, 22, 16, 25, 0x2E);
    CHECK(page_is_as_expected());
}

static void text(void)
{
    static uint8_t glyph_pixels[GLYPH_COUNT][W * H];
    font_t font;

    start();
    font.width = W;
    font.height = H;

    for (int i = 0; i < GLYPH_COUNT; i++) {
        memset(glyph_pixels[i], i + 1, sizeof glyph_pixels[i]);
        glyph_pixels[i][HOLE] = 0;
        font.glyphs[i] = small.view;
        font.glyphs[i].pixels = glyph_pixels[i];
    }

    render_text(&r, &font, 20, 30, " A\x1f\x9f\xa0!");
    expect(&font.glyphs[0], 20, 30, false, SCREEN_H);
    expect(&font.glyphs['A' - ' '], 28, 30, false, SCREEN_H);
    expect(&font.glyphs[127], 44, 30, false, SCREEN_H);
    expect(&font.glyphs[1], 60, 30, false, SCREEN_H);
    render_text(&r, &font, 304, 50, "AAA");
    render_text(&r, &font, 305, 60, "AAA");
    expect(&font.glyphs['A' - ' '], 304, 50, false, SCREEN_H);
    expect(&font.glyphs['A' - ' '], 312, 50, false, SCREEN_H);
    expect(&font.glyphs['A' - ' '], 305, 60, false, SCREEN_H);
    CHECK(page_is_as_expected());
}

/* ---- pages ---- */

static void pages(void)
{
    start();
    render_set_draw_page(&r, 1);
    render_put(&r, &small.view, 9, 9);
    CHECK(page_is_as_expected()); /* page 0 */
    CHECK(render_shown_pixels(&r) == r.pages[0]);
    render_show_page(&r, 1);
    CHECK(render_shown_pixels(&r) == r.pages[1]);
    expect(&small.view, 9, 9, false, SCREEN_H);
    CHECK(memcmp(r.pages[1], expected, sizeof expected) == 0);

    render_copy_page(&r, 1, PAGE_CLEAN);
    render_copy_page(&r, PAGE_CLEAN, 0);
    CHECK(page_is_as_expected());

    memset(r.pages[1], 99, sizeof r.pages[1]);
    render_copy_rect(&r, 1, 0, 8, 10, 12, 5);
    expect_box(8, 10, 19, 14, 99);
    render_copy_rect(&r, 1, 0, 0, 239, 320, 1);
    expect_box(0, 239, 319, 239, 99);
    CHECK(page_is_as_expected());
}

int main(void)
{
    starts_empty();
    sprite_skips_zero();
    on_map_is_cut_at_the_view();
    mirrored_is_in_place();
    on_screen_is_cut_at_240();
    put_is_cut_to_the_screen();
    centered();
    make_map();
    shows_the_map();
    a_tile_without_picture_is_black();
    animate();
    free(map);
    fill();
    outline();
    one_pixel();
    round_box();
    panel();
    text();
    pages();
    return check_result();
}
