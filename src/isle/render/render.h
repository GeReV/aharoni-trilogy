/* render.h: draws on pages of colour numbers what the original draws on the VGA's. */
#ifndef ISLE_RENDER_RENDER_H
#define ISLE_RENDER_RENDER_H

#include <stdint.h>

#include "isle/render/assets.h"

enum {
    SCREEN_W = 320,
    SCREEN_H = 240,
    VIEW_H = 192, /* the map is above, the bar with the messages below */
    PAGE_COUNT = 3,
    PAGE_CLEAN = 2 /* never shown: a copy of a screen without what moves on it */
};

/* The top left corner of the view, in pixels of the map. The original's ViewX is x / 8. */
typedef struct camera {
    int x, y;
} camera_t;

typedef struct renderer {
    uint8_t pages[PAGE_COUNT][SCREEN_W * SCREEN_H];
    uint8_t draw_page, shown_page;
} renderer_t;

/* All pages in colour 0; page 0 is drawn on and shown. */
void render_init(renderer_t *r);

/* vga_SetDrawPage, ISLE 1d56:009b */
void render_set_draw_page(renderer_t *r, uint8_t page);

/* page: 0 or 1. vga_ShowPage, ISLE 1d56:0067 */
void render_show_page(renderer_t *r, uint8_t page);

const uint8_t *render_shown_pixels(const renderer_t *r);

/* The original's clean page shares the VGA's memory with the tiles, which are loaded again after it was used. Here they do
 * not. vga_CopyPage, ISLE 1d56:0a62 */
void render_copy_page(renderer_t *r, uint8_t from, uint8_t to);

/* To the same place on another page. What is not on the screen is left out; the original's went on in the next row, or on
 * the next page. vga_CopyRect, ISLE 1d56:09de */
void render_copy_rect(renderer_t *r, uint8_t from, uint8_t to, int x, int y, int width, int height);

/* Fills the view, which must be inside the map. vga_DrawMap, ISLE 1d56:00df */
void render_map(renderer_t *r, const tile_set_t *tiles, const tile_map_t *map, camera_t camera);

/* Puts the next picture of each animated tile in view into the map. eng_AnimateTiles, ISLE 1f50:0b47 */
void render_animate_tiles(tile_map_t *map, const tile_set_t *tiles, int column, int row, int turn);

/* At a place of the map, cut at the view's edges, mirrored if facing is negative. eng_DrawOnMapDir, ISLE 1f50:03b6 */
void render_on_map(renderer_t *r, const sprite_t *sprite, int x, int y, int facing, camera_t camera);

/* The rest is at places on the screen, the bar included. What does not fit is cut. */

/* eng_DrawOnScreen, ISLE 1f50:022c */
void render_on_screen(renderer_t *r, const sprite_t *sprite, int x, int y);

/* Without the sprite's own offset. eng_DrawImage, ISLE 1f50:0192 */
void render_put(renderer_t *r, const image_view_t *view, int x, int y);

/* eng_DrawImageFlipped, ISLE 1f50:0370 */
void render_put_mirrored(renderer_t *r, const image_view_t *view, int x, int y);

/* x is the middle. eng_DrawImageCentred, ISLE 1f50:01d8 */
void render_put_centered(renderer_t *r, const image_view_t *view, int x, int y);

/* These must be on the screen. Both corners are drawn too. */

/* Nothing if x1 > x2 or y1 > y2. vga_FillRect, ISLE 1d56:12bb */
void render_fill(renderer_t *r, int x1, int y1, int x2, int y2, uint8_t color);

/* vga_DrawRect, ISLE 1d56:14f2 */
void render_outline(renderer_t *r, int x1, int y1, int x2, int y2, uint8_t color);

/* vga_PutPixel, ISLE 1d56:185a */
void render_pixel(renderer_t *r, int x, int y, uint8_t color);

/* A green box without its corners. eng_DrawRoundBox, ISLE 1f50:1d25 */
void render_round_box(renderer_t *r, int x, int y, int width, int height);

/* A brown box with two edges. eng_DrawPanel, ISLE 1f50:1d99 */
void render_panel(renderer_t *r, int x, int y, int width, int height);

/* Characters of code page 862, up to 9Fh. Leaves out what does not fit on the right. eng_DrawText, ISLE 1f50:31d7 */
void render_text(renderer_t *r, const font_t *font, int x, int y, const char *text);

#endif
