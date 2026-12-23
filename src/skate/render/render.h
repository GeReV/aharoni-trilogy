/* render.h: draws on two pages of colour numbers what the original draws on the VGA's. */
#ifndef SKATE_RENDER_RENDER_H
#define SKATE_RENDER_RENDER_H

#include <stddef.h>
#include <stdint.h>

#include "skate/render/assets.h"

enum {
    SCREEN_W = 320,
    SCREEN_H = 240,
    PLAYFIELD_H = 192, /* the panel is below it */
    PAGE_COUNT = 2,
    COLOR_BACKDROP = 1, /* the level's background: what render_sprite_behind draws on */
    COLOR_CLEARED = 2
};

/* The top left corner of the view, in pixels of the map. The original's scr_X is x / 8. */
typedef struct camera {
    int x, y;
} camera_t;

typedef struct renderer {
    uint8_t pages[PAGE_COUNT][SCREEN_W * SCREEN_H];
    uint8_t draw_page, shown_page;
} renderer_t;

/* Both pages in COLOR_CLEARED; page 0 is drawn on and shown. vga_ClearPages, SKATE 1ab3:17c4 */
void render_init(renderer_t *r);

/* vga_SetDrawPage, SKATE 1ab3:0063 */
void render_set_draw_page(renderer_t *r, uint8_t page);

/* vga_SetDisplayStart, SKATE 1ab3:004f */
void render_show_page(renderer_t *r, uint8_t page);

const uint8_t *render_shown_pixels(const renderer_t *r);

/* Fills the playfield. The view must be inside the map. vga_DrawTileMap, SKATE 1ab3:0080 */
void render_tile_map(renderer_t *r, const tile_set_t *set, const tile_map_t *map, camera_t camera);

/* Puts the next picture of each animated tile in view into the map. eng_AnimateVisibleTiles, SKATE 1c62:0f0d */
void render_animate_tiles(tile_map_t *map, const tile_set_t *set, int column, int row, int frame_count);

/* Places are in the map, and sprites are cut at the playfield's edges. eng_DrawSprite, SKATE 1c62:013b */
void render_sprite(renderer_t *r, const sprite_t *sprite, int x, int y, camera_t camera);

/* Mirrored if direction is negative. eng_DrawSpriteDir, SKATE 1c62:02e0 */
void render_sprite_facing(renderer_t *r, const sprite_t *sprite, int x, int y, int direction, camera_t camera);

/* Mirrored, always as far right as the original draws whole sprites, so that nothing hops at the playfield's edges. For
 * pictures between two of the original's. */
void render_sprite_mirrored(renderer_t *r, const sprite_t *sprite, int x, int y, camera_t camera);

/* Only where the backdrop is seen. The camera moves it by 2 / divisor. eng_DrawSpriteBehind, SKATE 1c62:044b */
void render_sprite_behind(renderer_t *r,
                          const sprite_t *sprite,
                          int x,
                          int y,
                          int divisor_x,
                          int divisor_y,
                          camera_t camera);

/* At a place on the screen, the panel included. An edited image that does not fit is cut. vga_PutSprite,
 * SKATE 1ab3:0e64 */
void render_put(renderer_t *r, const image_view_t *view, int x, int y);

/* On both pages. eng_DrawStatusPanel, SKATE 1c62:0d86 */
void render_panel(renderer_t *r, const image_view_t *panel);

/* Both corners are filled too. vga_FillRect, SKATE 1ab3:1595 */
void render_fill(renderer_t *r, int x1, int y1, int x2, int y2, uint8_t color);

/* Places are in the map; cut at the playfield's edges. eng_FillRectScrolled, SKATE 1c62:1240 */
void render_fill_scrolled(renderer_t *r, int x1, int y1, int x2, int y2, uint8_t color, camera_t camera);

/* Characters of code page 862. Leaves out what does not fit on the right, and what the fonts lack.
 * fnt_DrawText, SKATE 1db6:01c0 */
void render_characters(renderer_t *r, const font_t *font, int x, int y, const uint8_t *characters, size_t length);

/* The same for a C string, up to the right edge. */
void render_text(renderer_t *r, const font_t *font, int x, int y, const char *text);

#endif
