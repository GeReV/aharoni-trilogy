/* test_hud: the panel's routines, with a hand-made font and sprites. */
#include <stdio.h>
#include <string.h>

#include "skate/game/game.h"
#include "skate/game/hud.h"
#include "tests/common/check.h"

enum {
    CURSOR = 87,
    ITEM = 100,     /* two pictures: ITEM and ITEM + 1 */
    INK = 0x0F,     /* the font's */
    CURSOR_INK = 0x0E,
    ITEM_INK = 0x11 /* ITEM + 1 is ITEM_INK + 1 */
};

static game_t g;
static assets_t assets;
static sprite_t sprites[3];
static uint8_t ink[24 * 24], cursor_ink[8 * 4], item_ink[2][24 * 24];

static image_view_t view(const uint8_t *pixels, int width, int height)
{
    image_view_t v;

    v.pixels = pixels;
    v.stride = width;
    v.width = width;
    v.height = height;
    return v;
}

static void start(void)
{
    memset(&g, 0, sizeof g);
    memset(&assets, 0, sizeof assets);
    memset(ink, INK, sizeof ink);
    memset(cursor_ink, CURSOR_INK, sizeof cursor_ink);
    memset(item_ink[0], ITEM_INK, sizeof item_ink[0]);
    memset(item_ink[1], ITEM_INK + 1, sizeof item_ink[1]);
    assets.fonts[0].width = 8;
    assets.fonts[0].height = 8;
    for (int i = 0; i < GLYPH_COUNT; i++) {
        assets.fonts[0].glyphs[i] = view(ink, 8, 8);
    }
    sprites[0].view = view(cursor_ink, 8, 4);
    sprites[1].view = view(item_ink[0], 24, 24);
    sprites[2].view = view(item_ink[1], 24, 24);
    for (int i = 0; i < 3; i++) {
        sprites[i].box_w = (int16_t)sprites[i].view.width;
        sprites[i].box_h = (int16_t)sprites[i].view.height;
    }
    g.sprites.slots[CURSOR] = &sprites[0];
    g.sprites.slots[ITEM] = &sprites[1];
    g.sprites.slots[ITEM + 1] = &sprites[2];
    g.assets = &assets;
    render_init(&g.renderer);
    g.page = 1;
    render_set_draw_page(&g.renderer, 1);
}

static uint8_t pixel(int page, int x, int y)
{
    return g.renderer.pages[page][y * SCREEN_W + x];
}

/* After it, the same page is drawn on, as before. */
static void check_pages_kept(const char *name)
{
    if (!(g.page == 1 && g.renderer.draw_page == 1)) {
        fprintf(stderr, "test_hud: %s changed the page drawn on\n", name);
    }
    CHECK(g.page == 1 && g.renderer.draw_page == 1);
}

static void test_each_routine_flips_twice(void)
{
    start();
    hud_set_energy(&g, 40);
    check_pages_kept("hud_set_energy");
    hud_set_score(&g, 1234);
    check_pages_kept("hud_set_score");
    g.player.lives = 5;
    hud_draw_lives(&g);
    check_pages_kept("hud_draw_lives");
    hud_reset_slots(&g);
    check_pages_kept("hud_reset_slots");
    CHECK(hud_add_item(&g, ITEM, 2));
    check_pages_kept("hud_add_item");
    hud_move_cursor(&g, 1);
    check_pages_kept("hud_move_cursor");
    hud_remove_item(&g, 1);
    check_pages_kept("hud_remove_item");
    hud_put_icon(&g, 2, ITEM, 1);
    check_pages_kept("hud_put_icon");
}

static void test_both_pages_are_drawn(void)
{
    start();
    hud_set_energy(&g, 40);
    CHECK(pixel(0, 210, 225) == 0x20 && pixel(1, 210, 225) == 0x20);
    CHECK(pixel(0, 250, 225) == 0 && pixel(1, 250, 225) == 0);
    hud_set_score(&g, 7);
    CHECK(pixel(0, 260, 205) == INK && pixel(1, 260, 205) == INK);
    hud_put_icon(&g, 1, ITEM, 2);
    CHECK(pixel(0, 50, 210) != pixel(1, 50, 210)); /* each page another picture */
    CHECK(pixel(0, 50, 210) >= ITEM_INK && pixel(1, 50, 210) >= ITEM_INK);
}

static void test_low_energy_flashes(void)
{
    start();
    hud_set_energy(&g, 29);
    CHECK(pixel(0, 210, 225) != pixel(1, 210, 225));
    CHECK((pixel(0, 210, 225) == 0x36) != (pixel(1, 210, 225) == 0x36));
    hud_set_energy(&g, 30);
    CHECK(pixel(0, 210, 225) == 0x20 && pixel(1, 210, 225) == 0x20);
    hud_set_energy(&g, 100);
    CHECK(g.player.energy == MAX_ENERGY);
}

static void test_score_is_capped(void)
{
    start();
    hud_set_score(&g, 12345678);
    CHECK(g.score == 9999999);
    hud_set_score(&g, 9999999);
    CHECK(g.score == 9999999);
}

static void test_seventh_item_is_refused(void)
{
    start();
    hud_reset_slots(&g);
    for (int i = 1; i <= HUD_ITEM_SLOTS; i++) {
        CHECK(hud_add_item(&g, ITEM, 1));
        CHECK(g.hud_slots[i] == ITEM);
    }
    int16_t before[HUD_SLOTS];
    memcpy(before, g.hud_slots, sizeof before);
    uint8_t page0 = pixel(0, 18 + 7 * 24 + 4, 210);
    CHECK(!hud_add_item(&g, ITEM + 1, 1));
    CHECK(memcmp(before, g.hud_slots, sizeof before) == 0);
    CHECK(pixel(0, 18 + 7 * 24 + 4, 210) == page0);
    check_pages_kept("a refused item");
}

static void test_cursor_returns_to_slot_0(void)
{
    start();
    hud_reset_slots(&g);
    CHECK(hud_add_item(&g, ITEM, 1));
    CHECK(hud_add_item(&g, ITEM, 1));
    hud_move_cursor(&g, 2);
    CHECK(g.hud_cursor == 2);
    CHECK(pixel(0, 2 * 24 + 26, 230) == CURSOR_INK && pixel(1, 2 * 24 + 26, 230) == CURSOR_INK);
    hud_remove_item(&g, 2);
    CHECK(g.hud_cursor == 0);
    CHECK(g.hud_slots[2] == 0 && g.hud_slots[1] == ITEM);
    CHECK(pixel(0, 2 * 24 + 26, 230) == 0 && pixel(1, 2 * 24 + 26, 230) == 0);
    CHECK(pixel(0, 26, 230) == CURSOR_INK && pixel(1, 26, 230) == CURSOR_INK);
    CHECK(pixel(0, 2 * 24 + 30, 210) == 0 && pixel(1, 2 * 24 + 30, 210) == 0);
    hud_remove_item(&g, 0); /* slot 0 is never taken away */
    CHECK(g.hud_slots[0] == 1);
}

/* The largest font and a tall icon that the loader accepts. */
static void test_large_edited_art_is_cut(void)
{
    static uint8_t tall[32 * 149];

    start();
    memset(tall, ITEM_INK, sizeof tall);
    assets.fonts[0].width = assets.fonts[0].height = 32;
    for (int i = 0; i < GLYPH_COUNT; i++) {
        assets.fonts[0].glyphs[i] = view(tall, 32, 32);
    }
    sprites[1].view = view(tall, 24, 149);
    g.player.lives = 5;
    hud_draw_lives(&g);
    hud_set_score(&g, 1234567);
    CHECK(hud_add_item(&g, ITEM, 1));
    CHECK(pixel(0, 42, 204) == ITEM_INK && pixel(0, 42, SCREEN_H - 1) == ITEM_INK);
}

int main(void)
{
    test_each_routine_flips_twice();
    test_both_pages_are_drawn();
    test_low_energy_flashes();
    test_score_is_capped();
    test_seventh_item_is_refused();
    test_cursor_returns_to_slot_0();
    test_large_edited_art_is_cut();
    return check_result();
}
