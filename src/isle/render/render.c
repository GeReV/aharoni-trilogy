#include "isle/render/render.h"

#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

enum {
    VIEW_COLUMNS = SCREEN_W / TILE_SIZE,
    VIEW_ROWS = VIEW_H / TILE_SIZE,
    FIRST_CHARACTER = ' ',
    BOX_COLOR = 0xF6,
    BOX_EDGE = 0xF7,
    PANEL_COLOR = 0x2E,
    PANEL_EDGE = 0x28, /* the inner one */
    PANEL_OUTER_EDGE = 0x22
};

static uint8_t *page_at(renderer_t *r, int x, int y)
{
    return r->pages[r->draw_page] + (ptrdiff_t)y * SCREEN_W + x;
}

static int smaller(int a, int b)
{
    return a < b ? a : b;
}

static int larger(int a, int b)
{
    return a > b ? a : b;
}

/* ---- pages ---- */

void render_init(renderer_t *r)
{
    memset(r, 0, sizeof *r);
}

void render_set_draw_page(renderer_t *r, uint8_t page)
{
    assert(page < PAGE_COUNT);
    r->draw_page = page;
}

void render_show_page(renderer_t *r, uint8_t page)
{
    assert(page < PAGE_CLEAN);
    r->shown_page = page;
}

const uint8_t *render_shown_pixels(const renderer_t *r)
{
    return r->pages[r->shown_page];
}

void render_copy_page(renderer_t *r, uint8_t from, uint8_t to)
{
    render_copy_rect(r, from, to, 0, 0, SCREEN_W, SCREEN_H);
}

void render_copy_rect(renderer_t *r, uint8_t from, uint8_t to, int x, int y, int width, int height)
{
    assert(from < PAGE_COUNT && to < PAGE_COUNT && from != to);

    int left = larger(x, 0), right = smaller(x + width, SCREEN_W), bottom = smaller(y + height, SCREEN_H);

    if (left >= right) {
        return;
    }

    for (int row = larger(y, 0); row < bottom; row++) {
        size_t at = (size_t)row * SCREEN_W + (size_t)left;
        memcpy(r->pages[to] + at, r->pages[from] + at, (size_t)(right - left));
    }
}

/* ---- maps ---- */

/* The part of a tile that is in the view, its corner at x, y of the screen. All its colours are drawn, 0 too. A tile without
 * a picture is black; the original shows what is in the memory there. */
static void draw_tile(renderer_t *r, const image_view_t *tile, int x, int y)
{
    int left = larger(0, -x), right = smaller(TILE_SIZE, SCREEN_W - x);
    int top = larger(0, -y), bottom = smaller(TILE_SIZE, VIEW_H - y);

    if (tile->pixels == NULL) {
        render_fill(r, x + left, y + top, x + right - 1, y + bottom - 1, 0);
        return;
    }

    for (int row = top; row < bottom; row++) {
        memcpy(page_at(r, x + left, y + row), tile->pixels + (ptrdiff_t)row * tile->stride + left,
               (size_t)(right - left));
    }
}

void render_map(renderer_t *r, const tile_set_t *tiles, const tile_map_t *map, camera_t camera)
{
    assert(camera.x >= 0 && camera.x <= map->width * TILE_SIZE - SCREEN_W);
    assert(camera.y >= 0 && camera.y <= map->height * TILE_SIZE - VIEW_H);

    for (int column = camera.x / TILE_SIZE; column * TILE_SIZE < camera.x + SCREEN_W; column++) {
        const uint8_t *cells = map->cells + (ptrdiff_t)column * map->height;

        for (int row = camera.y / TILE_SIZE; row * TILE_SIZE < camera.y + VIEW_H; row++) {
            draw_tile(r, &tiles->tiles[cells[row]], column * TILE_SIZE - camera.x, row * TILE_SIZE - camera.y);
        }
    }
}

void render_animate_tiles(tile_map_t *map, const tile_set_t *tiles, int column, int row, int turn)
{
    int last_column = column + VIEW_COLUMNS < map->width ? column + VIEW_COLUMNS : column + VIEW_COLUMNS - 1;
    int last_row = row + VIEW_ROWS < map->height ? row + VIEW_ROWS : row + VIEW_ROWS - 1;

    assert(column >= 0 && last_column < map->width && row >= 0 && last_row < map->height);

    for (int x = column; x <= last_column; x++) {
        for (int y = row; y <= last_row; y++) {
            uint8_t *cell = &map->cells[x * map->height + y];
            const tile_info_t *info = &tiles->infos[*cell];

            if (info->length > 0) {
                *cell = (uint8_t)(info->first + turn / 2 % info->length);
            }
        }
    }
}

/* ---- pictures ---- */

static void draw_row(uint8_t *to, const uint8_t *from, const uint8_t *end)
{
    for (; from < end; from++, to++) {
        if (*from != 0) {
            *to = *from;
        }
    }
}

/* From behind the first pixel, down to end. */
static void draw_row_mirrored(uint8_t *to, const uint8_t *from, const uint8_t *end)
{
    while (from > end) {
        from--;

        if (*from != 0) {
            *to = *from;
        }

        to++;
    }
}

/* Draws what is on the screen above this height; colour 0 is left out. The original has four routines for this. The one for
 * the map cuts too much off a picture that starts above the view and is taller than it. No picture of the game is so tall,
 * so for an edited one this does the right thing instead. */
static void draw(renderer_t *r, const image_view_t *view, int x, int y, bool mirrored, int height)
{
    int left = larger(0, -x), right = smaller(view->width, SCREEN_W - x);
    int top = larger(0, -y), bottom = smaller(view->height, height - y);

    if (left >= right) {
        return;
    }

    for (int row = top; row < bottom; row++) {
        const uint8_t *pixels = view->pixels + (ptrdiff_t)row * view->stride;
        uint8_t *to = page_at(r, x + left, y + row);

        if (mirrored) {
            draw_row_mirrored(to, pixels + view->width - left, pixels + view->width - right);
        } else {
            draw_row(to, pixels + left, pixels + right);
        }
    }
}

void render_on_map(renderer_t *r, const sprite_t *sprite, int x, int y, int facing, camera_t camera)
{
    /* The offset is not mirrored. */
    draw(r, &sprite->view, x - camera.x + sprite->dx, y - camera.y + sprite->dy, facing < 0, VIEW_H);
}

void render_on_screen(renderer_t *r, const sprite_t *sprite, int x, int y)
{
    draw(r, &sprite->view, x + sprite->dx, y + sprite->dy, false, SCREEN_H);
}

void render_put(renderer_t *r, const image_view_t *view, int x, int y)
{
    draw(r, view, x, y, false, SCREEN_H);
}

void render_put_mirrored(renderer_t *r, const image_view_t *view, int x, int y)
{
    draw(r, view, x, y, true, SCREEN_H);
}

void render_put_centered(renderer_t *r, const image_view_t *view, int x, int y)
{
    draw(r, view, x - view->width / 2, y, false, SCREEN_H);
}

/* ---- boxes and text ---- */

void render_fill(renderer_t *r, int x1, int y1, int x2, int y2, uint8_t color)
{
    if (x1 > x2 || y1 > y2) {
        return;
    }

    assert(x1 >= 0 && y1 >= 0 && x2 < SCREEN_W && y2 < SCREEN_H);

    for (int y = y1; y <= y2; y++) {
        memset(page_at(r, x1, y), color, (size_t)(x2 - x1) + 1);
    }
}

void render_outline(renderer_t *r, int x1, int y1, int x2, int y2, uint8_t color)
{
    /* Narrower ones come out wrong in the original, which draws none. */
    assert(x1 / 4 < x2 / 4 && y1 <= y2);

    render_fill(r, x1, y1, x2, y1, color);
    render_fill(r, x1, y2, x2, y2, color);
    render_fill(r, x1, y1, x1, y2, color);
    render_fill(r, x2, y1, x2, y2, color);
}

void render_pixel(renderer_t *r, int x, int y, uint8_t color)
{
    assert(x >= 0 && y >= 0 && x < SCREEN_W && y < SCREEN_H);
    *page_at(r, x, y) = color;
}

void render_round_box(renderer_t *r, int x, int y, int width, int height)
{
    render_fill(r, x, y + 1, x + width - 1, y + height - 2, BOX_EDGE);
    render_fill(r, x + 1, y, x + width - 2, y + height - 1, BOX_EDGE);
    render_fill(r, x + 1, y + 1, x + width - 2, y + height - 2, BOX_COLOR);
}

void render_panel(renderer_t *r, int x, int y, int width, int height)
{
    render_fill(r, x, y, x + width - 1, y + height - 1, PANEL_OUTER_EDGE);
    render_fill(r, x + 1, y + 1, x + width - 2, y + height - 2, PANEL_EDGE);
    render_fill(r, x + 2, y + 2, x + width - 3, y + height - 3, PANEL_COLOR);
}

void render_text(renderer_t *r, const font_t *font, int x, int y, const char *text)
{
    for (; *text != '\0' && x + font->width <= SCREEN_W; text++) {
        int glyph = (unsigned char)*text - FIRST_CHARACTER;

        if (glyph >= 0 && glyph < GLYPH_COUNT) {
            render_put(r, &font->glyphs[glyph], x, y);
        }

        x += font->width;
    }
}
