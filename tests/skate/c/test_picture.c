/* Recorded pictures: drawing them, and what is seen on the way from one to another. */
#include "skate/render/picture.h"

#include <stdlib.h>
#include <string.h>

#include "tests/common/check.h"

enum {
    MAP_W = 40,
    MAP_H = 30,
    SPRITE_W = 8,
    SPRITE_H = 4,
    INK = 200,
    LEFT_INK = 201, /* the sprite's first column */
    PAPER = 90,
    GLYPH_INK = 77
};

static uint8_t tile_pixels[2][TILE_SIZE * TILE_SIZE];
static uint8_t sprite_pixels[SPRITE_W * SPRITE_H];
static uint8_t glyph_pixels[8 * 8];
static tile_set_t set;
static tile_map_t map;
static sprite_t sprite;
static font_t font;
static picture_recorder_t recorder;
static renderer_t r, other;
static slide_t slide;

static void start(void)
{
    memset(&set, 0, sizeof set);
    memset(&map, 0, sizeof map);
    memset(&recorder, 0, sizeof recorder);
    set.count = 2;

    for (int t = 0; t < 2; t++) {
        for (int i = 0; i < TILE_SIZE * TILE_SIZE; i++) {
            tile_pixels[t][i] = (uint8_t)(t == 0 ? COLOR_BACKDROP : 20 + i % 50);
        }

        set.tiles[t].pixels = tile_pixels[t];
        set.tiles[t].stride = set.tiles[t].width = set.tiles[t].height = TILE_SIZE;
    }

    map.width = MAP_W;
    map.height = MAP_H;
    memset(sprite_pixels, INK, sizeof sprite_pixels);

    for (int row = 0; row < SPRITE_H; row++) {
        sprite_pixels[(size_t)row * SPRITE_W] = LEFT_INK;
    }

    memset(&sprite, 0, sizeof sprite);
    sprite.view.pixels = sprite_pixels;
    sprite.view.stride = sprite.view.width = SPRITE_W;
    sprite.view.height = SPRITE_H;
    memset(glyph_pixels, GLYPH_INK, sizeof glyph_pixels);
    font.width = font.height = 8;

    for (int i = 0; i < GLYPH_COUNT; i++) {
        font.glyphs[i].pixels = glyph_pixels;
        font.glyphs[i].stride = font.glyphs[i].width = font.glyphs[i].height = 8;
    }

    render_init(&r);
    render_init(&other);
}

static camera_t at(int x, int y)
{
    camera_t camera;
    camera.x = x;
    camera.y = y;
    return camera;
}

static picture_item_t thing(uint32_t id, int x, int y)
{
    picture_item_t item;
    memset(&item, 0, sizeof item);
    item.id = id;
    item.kind = ITEM_SPRITE;
    item.x = (int16_t)x;
    item.y = (int16_t)y;
    item.sprite = &sprite;
    return item;
}

/* Records a picture with one item. */
static const picture_t *with(picture_item_t item, camera_t camera)
{
    picture_t *p = picture_begin(&recorder, &set, &map, camera);
    picture_add(p, &item);
    picture_end(&recorder);
    return picture_finished(&recorder, 0);
}

typedef struct place {
    int x, y;
} place_t;

/* The top left pixel of a colour on the page, or -1, -1. */
static place_t find(const renderer_t *page, uint8_t color)
{
    place_t p = {-1, -1};

    for (int i = 0; i < SCREEN_W * PLAYFIELD_H; i++) {
        int x = i % SCREEN_W;

        if (page->pages[0][i] == color && (p.x < 0 || x < p.x)) {
            p.x = x;
            p.y = p.y < 0 ? i / SCREEN_W : p.y;
        }
    }

    return p;
}

/* Where the thing is on the screen on the way from one picture to the next. */
static place_t seen(const picture_t *current, const picture_t *next, int progress)
{
    slide_stay(&slide, current);
    slide_turn(&slide, SLIDE_END, current, next);
    slide_draw(&slide, &r, progress);
    return find(&r, LEFT_INK);
}

static void test_end_is_the_picture(void)
{
    picture_t *p;
    picture_item_t item;

    start();
    map.cells[3 * MAP_H + 4] = 1;

    for (int i = 0; i < 2; i++) {
        p = picture_begin(&recorder, &set, &map, at(i * 8, i * 3));
        item = thing(30, 40 + i * 5, 50);
        item.kind = ITEM_BEHIND;
        item.x2 = item.y2 = 3;
        picture_add(p, &item);
        item = thing(31, 100 + i * 9, 80);
        item.direction = -1;
        picture_add(p, &item);
        item = thing(24, 60 + i * 4, 90);
        item.kind = ITEM_FILL;
        item.x2 = (int16_t)(item.x + 30);
        item.y2 = 100;
        item.color = PAPER;
        picture_add(p, &item);
        picture_add_text(p, &font, 200, 20, (const uint8_t *)"abc", 3);
        picture_end(&recorder);
    }

    CHECK(picture_count(&recorder) == 2);
    slide_stay(&slide, picture_finished(&recorder, 1));
    slide_turn(&slide, SLIDE_END, picture_finished(&recorder, 1), picture_finished(&recorder, 0));
    slide_draw(&slide, &r, SLIDE_END);
    picture_draw(picture_finished(&recorder, 0), &other);
    CHECK(memcmp(r.pages[0], other.pages[0], sizeof r.pages[0]) == 0);
    CHECK(find(&r, LEFT_INK).x >= 0 && find(&r, PAPER).x == 64 - 8 && find(&r, GLYPH_INK).x == 200);
    slide_draw(&slide, &r, 0);
    picture_draw(picture_finished(&recorder, 1), &other);
    CHECK(memcmp(r.pages[0], other.pages[0], sizeof r.pages[0]) == 0);
}

static void test_halfway(void)
{
    start();
    const picture_t *a = with(thing(30, 100, 60), at(8, 0));
    const picture_t *b = with(thing(30, 116, 60), at(16, 4));

    CHECK(seen(a, b, 128).x == 108 - 12 && seen(a, b, 128).y == 58);

    /* what moves with the camera stands still on the screen */
    a = with(thing(30, 100, 60), at(8, 0));
    b = with(thing(30, 113, 67), at(21, 7));

    for (int progress = 0; progress <= SLIDE_END; progress++) {
        place_t p = seen(a, b, progress);
        CHECK(p.x == 92 && p.y == 60);
    }
}

static void test_behind_follows_the_sliding_camera(void)
{
    start();
    picture_item_t item = thing(30, 150, 100);
    item.kind = ITEM_BEHIND;
    item.x2 = 4;
    item.y2 = 8;
    const picture_t *a = with(item, at(0, 0));
    const picture_t *b = with(item, at(32, 32));

    for (int progress = 0; progress <= SLIDE_END; progress += 32) {
        place_t p = seen(a, b, progress);
        int camera = progress / 8;
        CHECK(p.x == 150 - camera * 2 / 4 && p.y == 100 - camera * 2 / 8);
    }
}

static void test_jumps(void)
{
    start();
    const picture_t *a = with(thing(30, 100, 60), at(0, 0));
    const picture_t *b = with(thing(30, 132, 60), at(0, 0));
    CHECK(seen(a, b, 0).x == 100);

    a = with(thing(30, 100, 60), at(0, 0));
    b = with(thing(30, 133, 60), at(0, 0));
    CHECK(seen(a, b, 0).x == 133);

    a = with(thing(30, 100, 60), at(0, 0));
    b = with(thing(30, 104, 93), at(0, 0));
    CHECK(seen(a, b, 0).x == 104 && seen(a, b, 0).y == 93);

    /* the view jumps: everything is there at once */
    a = with(thing(30, 100, 60), at(0, 0));
    b = with(thing(30, 110, 60), at(0, 33));
    CHECK(seen(a, b, 0).x == 110 && seen(a, b, 0).y == 27);

    a = with(thing(30, 100, 60), at(40, 0));
    b = with(thing(30, 110, 60), at(7, 0));
    CHECK(seen(a, b, 0).x == 103);
}

static void test_new_and_gone(void)
{
    start();
    const picture_t *a = with(thing(30, 100, 60), at(0, 0));
    const picture_t *b = with(thing(31, 110, 60), at(0, 0));
    CHECK(seen(a, b, 0).x == 110);
    CHECK(slide.to.count == 1);

    a = with(thing(0, 100, 60), at(0, 0));
    b = with(thing(0, 110, 60), at(0, 0));
    CHECK(seen(a, b, 0).x == 110);
}

static void test_origin(void)
{
    start();
    const picture_t *a = with(thing(1, 100, 200 - 100), at(0, 0));
    picture_item_t turned = thing(1, 108, 200 - 100);
    turned.origin_x = 14;
    const picture_t *b = with(turned, at(0, 0));
    CHECK(seen(a, b, 0).x == 114 && seen(a, b, SLIDE_END).x == 108 && seen(a, b, 128).x == 111);

    a = with(thing(1, 100, 160), at(0, 0));
    picture_item_t hanging = thing(1, 108, 102);
    hanging.origin_y = -58;
    b = with(hanging, at(0, 0));

    for (int progress = 0; progress <= SLIDE_END; progress += 64) {
        CHECK(seen(a, b, progress).y == 102 && seen(a, b, progress).x == 100 + progress / 32);
    }
}

static void test_turning_midway(void)
{
    start();
    const picture_t *a = with(thing(30, 100, 60), at(0, 0));
    const picture_t *b = with(thing(30, 116, 60), at(8, 0));
    place_t before = seen(a, b, 128);
    static picture_t elsewhere;
    elsewhere = *b;
    elsewhere.items[0].x = 100;
    elsewhere.items[0].y = 44;
    elsewhere.camera.x = 0;

    CHECK(slide_goes_to(&slide, b) && !slide_goes_to(&slide, &elsewhere));
    slide_turn(&slide, 128, a, &elsewhere);
    slide_draw(&slide, &r, 0);
    CHECK(find(&r, LEFT_INK).x == before.x && find(&r, LEFT_INK).y == before.y);
    slide_draw(&slide, &r, SLIDE_END);
    CHECK(find(&r, LEFT_INK).x == 100 && find(&r, LEFT_INK).y == 44);
}

/* The original draws whole mirrored sprites 4 pixels further right than cut ones. On the way that would be a hop. */
static void test_mirrored_does_not_hop(void)
{
    for (int side = 0; side < 2; side++) {
        start();
        int from = side == 0 ? -12 : SCREEN_W - 20;
        picture_item_t item = thing(30, from, 60);
        item.direction = -1;
        const picture_t *a = with(item, at(0, 0));
        item.x = (int16_t)(from + 32);
        const picture_t *b = with(item, at(0, 0));

        for (int progress = 0; progress <= SLIDE_END; progress += 8) {
            (void)seen(a, b, progress);
            int x = from + progress / 8 + 4; /* its left edge; the first column is now the last */

            for (int column = 0; column < SCREEN_W; column++) {
                bool in = column >= x && column < x + SPRITE_W;
                uint8_t want = COLOR_BACKDROP;

                if (in) {
                    want = column == x + SPRITE_W - 1 ? LEFT_INK : INK;
                }

                CHECK(r.pages[0][60 * SCREEN_W + column] == want);
            }

            CHECK(r.pages[0][(size_t)(60 + SPRITE_H) * SCREEN_W] == COLOR_BACKDROP);
        }
    }
}

static void test_fill_slides_whole(void)
{
    start();
    picture_item_t paper = thing(24, 100, 60);
    paper.kind = ITEM_FILL;
    paper.color = PAPER;
    paper.x2 = 110;
    paper.y2 = 70;
    const picture_t *a = with(paper, at(0, 0));
    paper.x = 80;
    paper.x2 = 120;
    const picture_t *b = with(paper, at(0, 0));

    (void)seen(a, b, 128);
    CHECK(r.pages[0][60 * SCREEN_W + 89] == COLOR_BACKDROP && r.pages[0][60 * SCREEN_W + 90] == PAPER);
    CHECK(r.pages[0][60 * SCREEN_W + 115] == PAPER && r.pages[0][60 * SCREEN_W + 116] == COLOR_BACKDROP);
}

static void test_full_and_cut(void)
{
    start();
    picture_t *p = picture_begin(&recorder, &set, &map, at(0, 0));

    for (int i = 0; i <= MAX_PICTURE_ITEMS; i++) {
        picture_item_t item = thing((uint32_t)i + 30, i, 10);
        picture_add(p, &item);
    }

    CHECK(p->count == MAX_PICTURE_ITEMS && p->items[MAX_PICTURE_ITEMS - 1].x == MAX_PICTURE_ITEMS - 1);
    p = picture_begin(&recorder, NULL, NULL, at(0, 0)); /* drops it; no map: black */
    CHECK(p->count == 0);

    for (int i = 0; i <= MAX_PICTURE_TEXTS; i++) {
        picture_add_text(p, &font, 0, 0, (const uint8_t *)"a", 1);
    }

    CHECK(p->text_count == MAX_PICTURE_TEXTS && p->count == MAX_PICTURE_TEXTS);
    p->count = 0;
    picture_end(&recorder);
    CHECK(picture_count(&recorder) == 1);
    picture_draw(picture_finished(&recorder, 0), &r);
    CHECK(r.pages[0][0] == 0 && r.pages[0][SCREEN_W * PLAYFIELD_H - 1] == 0);
    CHECK(r.pages[0][(size_t)SCREEN_W * PLAYFIELD_H] == COLOR_CLEARED);
    picture_reset(&recorder);
    CHECK(picture_count(&recorder) == 0);
}

int main(void)
{
    test_end_is_the_picture();
    test_halfway();
    test_behind_follows_the_sliding_camera();
    test_jumps();
    test_new_and_gone();
    test_origin();
    test_turning_midway();
    test_mirrored_does_not_hop();
    test_fill_slides_whole();
    test_full_and_cut();
    return check_result();
}
