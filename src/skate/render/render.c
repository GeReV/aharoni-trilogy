#include "skate/render/render.h"

#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

enum {
    VIEW_COLUMNS = SCREEN_W / TILE_SIZE,
    VIEW_ROWS = PLAYFIELD_H / TILE_SIZE,
    MIRROR_SHIFT = 4,
    FIRST_CHARACTER = ' '
};

/* Where an image goes, and the part of it that is seen: columns and rows of the image as it is drawn. */
typedef struct placement {
    int x, y;
    int left, right, top, bottom; /* right and bottom are the first ones not seen */
} placement_t;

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

/* False if nothing of the sprite is in the playfield. */
static bool place_sprite(const image_view_t *view, int x, int y, placement_t *place)
{
    place->x = x;
    place->y = y;
    place->left = larger(0, -x);
    place->top = larger(0, -y);
    place->right = smaller(view->width, SCREEN_W - x);
    place->bottom = smaller(view->height, PLAYFIELD_H - y);
    return place->left < place->right && place->top < place->bottom;
}

static bool is_whole(const image_view_t *view, const placement_t *place)
{
    return place->left == 0 && place->top == 0 && place->right == view->width && place->bottom == view->height;
}

static void draw(renderer_t *r, const image_view_t *view, const placement_t *place)
{
    for (int row = place->top; row < place->bottom; row++) {
        const uint8_t *from = view->pixels + (ptrdiff_t)row * view->stride;
        uint8_t *to = page_at(r, place->x + place->left, place->y + row);

        for (int column = place->left; column < place->right; column++) {
            if (from[column] != 0) {
                *to = from[column];
            }

            to++;
        }
    }
}

static void draw_mirrored(renderer_t *r, const image_view_t *view, const placement_t *place)
{
    for (int row = place->top; row < place->bottom; row++) {
        const uint8_t *from = view->pixels + (ptrdiff_t)row * view->stride + view->width - 1;
        uint8_t *to = page_at(r, place->x + place->left, place->y + row);

        for (int column = place->left; column < place->right; column++) {
            if (from[-column] != 0) {
                *to = from[-column];
            }

            to++;
        }
    }
}

/* ---- pages ---- */

void render_init(renderer_t *r)
{
    memset(r->pages, COLOR_CLEARED, sizeof r->pages);
    r->draw_page = 0;
    r->shown_page = 0;
}

void render_set_draw_page(renderer_t *r, uint8_t page)
{
    assert(page < PAGE_COUNT);
    r->draw_page = page;
}

void render_show_page(renderer_t *r, uint8_t page)
{
    assert(page < PAGE_COUNT);
    r->shown_page = page;
}

const uint8_t *render_shown_pixels(const renderer_t *r)
{
    return r->pages[r->shown_page];
}

/* ---- maps ---- */

/* The part of a tile that is in the playfield, its corner at x, y of the screen. */
static void draw_tile(renderer_t *r, const image_view_t *tile, int x, int y)
{
    int left = larger(0, -x), right = smaller(TILE_SIZE, SCREEN_W - x);
    int top = larger(0, -y), bottom = smaller(TILE_SIZE, PLAYFIELD_H - y);

    for (int row = top; row < bottom; row++) {
        memcpy(page_at(r, x + left, y + row), tile->pixels + (ptrdiff_t)row * tile->stride + left,
               (size_t)(right - left));
    }
}

void render_tile_map(renderer_t *r, const tile_set_t *set, const tile_map_t *map, camera_t camera)
{
    assert(camera.x >= 0 && camera.x <= map->width * TILE_SIZE - SCREEN_W);
    assert(camera.y >= 0 && camera.y <= map->height * TILE_SIZE - PLAYFIELD_H);

    int first_column = camera.x / TILE_SIZE, first_row = camera.y / TILE_SIZE;

    for (int column = first_column; column * TILE_SIZE < camera.x + SCREEN_W; column++) {
        const uint8_t *cells = map->cells + (ptrdiff_t)column * map->height;

        for (int row = first_row; row * TILE_SIZE < camera.y + PLAYFIELD_H; row++) {
            draw_tile(r, &set->tiles[cells[row]], column * TILE_SIZE - camera.x, row * TILE_SIZE - camera.y);
        }
    }
}

void render_animate_tiles(tile_map_t *map, const tile_set_t *set, int column, int row, int frame_count)
{
    int last_column = column + VIEW_COLUMNS < map->width ? column + VIEW_COLUMNS : column + VIEW_COLUMNS - 1;
    int last_row = row + VIEW_ROWS < map->height ? row + VIEW_ROWS : row + VIEW_ROWS - 1;

    assert(column >= 0 && last_column < map->width && row >= 0 && last_row < map->height);

    for (int c = column; c <= last_column; c++) {
        for (int r = row; r <= last_row; r++) {
            uint8_t *cell = &map->cells[c * map->height + r];
            const tile_attribute_t *attribute = &set->attributes[*cell];

            if (attribute->anim_count > 0) {
                *cell = (uint8_t)(attribute->anim_base + frame_count % attribute->anim_count);
            }
        }
    }
}

/* ---- sprites ---- */

void render_sprite(renderer_t *r, const sprite_t *sprite, int x, int y, camera_t camera)
{
    placement_t place;

    assert(sprite != NULL);

    if (place_sprite(&sprite->view, x - camera.x + sprite->dx, y - camera.y + sprite->dy, &place)) {
        draw(r, &sprite->view, &place);
    }
}

void render_sprite_facing(renderer_t *r, const sprite_t *sprite, int x, int y, int direction, camera_t camera)
{
    placement_t place;

    assert(sprite != NULL);

    if (direction >= 0) {
        render_sprite(r, sprite, x, y, camera);
        return;
    }

    if (!place_sprite(&sprite->view, x - camera.x + sprite->dx, y - camera.y + sprite->dy, &place)) {
        return;
    }

    /* vga_PutSpriteMirror, SKATE 1ab3:0fc2, which draws whole sprites, starts one byte of the VGA's memory too far
     * right: 4 pixels. vga_PutSpriteClippedMirror, 1ab3:0bd3, does not, so sprites jump at the edges. What goes past
     * the right edge comes out at the left of the next row, as it does here: the page's rows follow each other. */
    if (is_whole(&sprite->view, &place)) {
        place.x += MIRROR_SHIFT;
    }

    draw_mirrored(r, &sprite->view, &place);
}

void render_sprite_mirrored(renderer_t *r, const sprite_t *sprite, int x, int y, camera_t camera)
{
    placement_t place;

    assert(sprite != NULL);

    if (place_sprite(&sprite->view, x - camera.x + sprite->dx + MIRROR_SHIFT, y - camera.y + sprite->dy, &place)) {
        draw_mirrored(r, &sprite->view, &place);
    }
}

void render_sprite_behind(renderer_t *r,
                          const sprite_t *sprite,
                          int x,
                          int y,
                          int divisor_x,
                          int divisor_y,
                          camera_t camera)
{
    placement_t place;

    assert(sprite != NULL && divisor_x != 0 && divisor_y != 0);
    x += sprite->dx - camera.x * 2 / divisor_x;
    y += sprite->dy - camera.y * 2 / divisor_y;

    if (!place_sprite(&sprite->view, x, y, &place)) {
        return;
    }

    /* The sprite's 0s are drawn too. */
    for (int row = place.top; row < place.bottom; row++) {
        const uint8_t *from = sprite->view.pixels + (ptrdiff_t)row * sprite->view.stride;
        uint8_t *to = page_at(r, x + place.left, y + row);

        for (int column = place.left; column < place.right; column++) {
            if (*to == COLOR_BACKDROP) {
                *to = from[column];
            }

            to++;
        }
    }
}

/* ---- places on the screen ---- */

void render_put(renderer_t *r, const image_view_t *view, int x, int y)
{
    placement_t place;

    place.x = x;
    place.y = y;
    place.left = larger(0, -x);
    place.top = larger(0, -y);
    place.right = smaller(view->width, SCREEN_W - x);
    place.bottom = smaller(view->height, SCREEN_H - y);

    if (place.left < place.right && place.top < place.bottom) {
        draw(r, view, &place);
    }
}

void render_panel(renderer_t *r, const image_view_t *panel)
{
    uint8_t page = r->draw_page;

    for (int i = 0; i < PAGE_COUNT; i++) {
        render_set_draw_page(r, (uint8_t)i);
        render_put(r, panel, 0, PLAYFIELD_H);
    }

    render_set_draw_page(r, page);
}

void render_fill(renderer_t *r, int x1, int y1, int x2, int y2, uint8_t color)
{
    assert(x1 >= 0 && y1 >= 0 && x2 < SCREEN_W && y2 < SCREEN_H);

    if (x1 > x2) {
        return;
    }

    for (int y = y1; y <= y2; y++) {
        memset(page_at(r, x1, y), color, (size_t)x2 - (size_t)x1 + 1);
    }
}

void render_fill_scrolled(renderer_t *r, int x1, int y1, int x2, int y2, uint8_t color, camera_t camera)
{
    x1 = larger(x1 - camera.x, 0);
    y1 = larger(y1 - camera.y, 0);
    x2 = smaller(x2 - camera.x, SCREEN_W - 1);
    y2 = smaller(y2 - camera.y, PLAYFIELD_H - 1);

    if (x1 <= x2 && y1 <= y2) {
        render_fill(r, x1, y1, x2, y2, color);
    }
}

void render_characters(renderer_t *r, const font_t *font, int x, int y, const uint8_t *characters, size_t length)
{
    for (size_t i = 0; i < length; i++) {
        int glyph = characters[i] - FIRST_CHARACTER;

        if (glyph >= 0 && glyph < GLYPH_COUNT && x + font->width <= SCREEN_W) {
            render_put(r, &font->glyphs[glyph], x, y);
        }

        x += font->width;
    }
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
