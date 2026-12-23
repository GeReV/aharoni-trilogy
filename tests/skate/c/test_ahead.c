/* What must not happen when the game looks ahead, and that a key shows. That it sees the right thing in every level is
 * checked by skate_trace_main --ahead. */
#include "skate/game/ahead.h"

#include <stdio.h>
#include <string.h>

#include "host/headless/host_headless.h"
#include "skate/game/actor.h"
#include "tests/common/check.h"

enum {
    FLOOR = 1,
    FLOOR_ROW = 7,
    FLOOR_Y = 123 /* where the skater stands on it */
};

static game_t g, before;
static assets_t assets;
static tile_set_t tiles;
static sprite_t sprite;
static uint8_t pixels[TILE_SIZE * TILE_SIZE];
static int chip_writes;

static void count_write(void *context, uint32_t tick, chip_write_t write)
{
    (void)context;
    (void)tick;
    (void)write;
    chip_writes++;
}

static void set_map(int width, int height, int floor_row, uint8_t floor_height)
{
    memset(&g.map, 0, sizeof g.map);
    g.map.width = width;
    g.map.height = height;
    g.tile_attributes[FLOOR].half[0] = g.tile_attributes[FLOOR].half[1] = (uint8_t)(TER_GROUND | floor_height);

    for (int column = 0; column < width; column++) {
        g.map.cells[column * height + floor_row] = FLOOR;
    }
}

/* The skater on the floor of level 1, where a hint is. */
static void start(void)
{
    static songs_t songs;

    memset(&g, 0, sizeof g);
    memset(&sprite, 0, sizeof sprite);
    sprite.view.pixels = pixels;
    sprite.view.stride = sprite.view.width = sprite.view.height = TILE_SIZE;
    sprite.box_w = sprite.box_h = TILE_SIZE;

    for (int i = 0; i < MAX_TILES; i++) {
        tiles.tiles[i] = sprite.view;
    }

    for (int i = 0; i < SPRITE_SLOTS; i++) {
        g.sprites.slots[i] = &sprite;
    }

    g.assets = &assets;
    g.tile_set = &tiles;
    keys_init(&g.keys);
    render_init(&g.renderer);
    sound_init(&g.sound, &songs, SOUND_ADLIB, count_write, NULL);
    g.sound.on = true;
    g.level = 1;
    g.detail = 2;
    g.weapon = 1;
    g.actor_top = 30;
    g.in_level = true;
    g.scores_path = "test_ahead_must_not_write_this";
    set_map(80, 30, FLOOR_ROW, 3);
    g.player.state = PS_RIDE_RIGHT;
    g.player.facing = 8;
    g.player.x = 1080;
    g.player.y = g.player.y2 = g.player.y_at_frame = FLOOR_Y;
    g.player.energy = 40;
    g.player.lives = 1;
    g.scr_x = 115;
    g.message[0] = 0;
    g.random_seed = 5;
    chip_writes = 0;
}

/* Looks ahead and checks that nobody could notice. */
static const picture_t *look(void)
{
    static picture_t first;
    uint32_t time = host_time_ms();
    int pictures = headless_present_count();

    memcpy(&before, &g, sizeof g);
    const picture_t *p = ahead_picture(&g);

    if (p != NULL) {
        first = *p;
        p = ahead_picture(&g);
        CHECK(p != NULL && p->count == first.count && p->camera.x == first.camera.x && p->camera.y == first.camera.y);

        for (int i = 0; p != NULL && i < first.count; i++) {
            CHECK(p->items[i].id == first.items[i].id && p->items[i].x == first.items[i].x &&
                  p->items[i].y == first.items[i].y && p->items[i].sprite == first.items[i].sprite);
        }
    }

    /* NOLINTNEXTLINE(bugprone-suspicious-memory-comparison,cert-exp42-c,cert-flp37-c): memcpy made both, padding too */
    CHECK(memcmp(&before, &g, sizeof g) == 0);
    CHECK(host_time_ms() == time && headless_present_count() == pictures && chip_writes == 0);
    CHECK(fopen(g.scores_path, "rb") == NULL);
    return p;
}

static const picture_item_t *item(const picture_t *p, uint32_t id)
{
    for (int i = 0; p != NULL && i < p->count; i++) {
        if (p->items[i].id == id) {
            return &p->items[i];
        }
    }

    return NULL;
}

static void test_a_key_shows(void)
{
    start();
    const picture_item_t *skater = item(look(), ID_PLAYER);
    CHECK(skater != NULL && skater->x == 1080 && skater->y == FLOOR_Y);

    keys_press(&g.keys, SC_RIGHT);
    skater = item(look(), ID_PLAYER);
    CHECK(skater != NULL && skater->x == 1088 && skater->y == FLOOR_Y);

    start();
    keys_press(&g.keys, SC_Z);
    CHECK(look() != NULL);
}

static void test_others_move(void)
{
    static const actor_model_t model = {1, 1100, 60, 5, 3, KIND_FALLING, 0, 2, 0, 0};

    start();
    CHECK(actor_spawn(&g, &model));
    const picture_item_t *thing = item(look(), g.actors[31].serial);
    CHECK(thing != NULL && thing->x == 1105 && thing->y == 63);
}

static void press(uint8_t with, uint8_t key)
{
    start();

    if (with != 0) {
        keys_press(&g.keys, with);
        keys_flush(&g.keys);
    }

    keys_press(&g.keys, key);
}

static void test_nothing_happens_outside(void)
{
    press(0, SC_F1);
    CHECK(look() == NULL);
    press(0, SC_ESC);
    CHECK(look() == NULL);
    press(SC_CTRL, SC_ESC);
    CHECK(look() == NULL);
    press(SC_CTRL, SC_S);
    CHECK(look() != NULL);
    press(0, SC_F2);
    CHECK(look() != NULL);
    press(0, SC_ENTER); /* the hint */
    CHECK(look() == NULL);

    press(0, SC_ENTER); /* an item that does nothing here */
    g.hud_cursor = 1;
    g.hud_slots[1] = ITEM_KEY_L1;
    CHECK(look() != NULL);

    start();
    g.event = SND_FLYER;
    CHECK(look() != NULL);
}

static void test_the_level_ends(void)
{
    start();
    g.scr_y = 0;
    g.map.cells[(1080 / 16) * 30 + FLOOR_ROW] = 0;
    g.player.state = PS_KILLED;
    g.player.vy = 16;
    g.player.y = g.player.y2 = 230;
    CHECK(look() == NULL);

    start();
    g.exit_open = true;
    CHECK(look() == NULL);

    /* level 4's way out: the flyer comes */
    start();
    g.level = 4;
    set_map(292, 34, 28, 15);
    g.player.x = 4528;
    g.player.y = g.player.y2 = g.player.y_at_frame = 447;
    g.scr_x = 292 * 2 - 40;
    g.scr_y = 300;
    CHECK(look() == NULL);
}

static void test_only_while_a_level_waits(void)
{
    start();
    g.in_level = false;
    CHECK(look() == NULL);
}

int main(void)
{
    test_a_key_shows();
    test_others_move();
    test_nothing_happens_outside();
    test_the_level_ends();
    test_only_while_a_level_waits();
    return check_result();
}
