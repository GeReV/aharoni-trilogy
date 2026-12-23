/* What must not happen when the game looks ahead, and that a key shows. That it sees the right thing in every level is
 * checked by skate_trace_main --ahead. */
#include "skate/game/ahead.h"

#include <stdio.h>
#include <string.h>

#include "host/headless/host_headless.h"
#include "skate/game/actor.h"
#include "tests/common/check.h"
#include "tests/skate/c/small_level.h"

static game_t before;

static void start(void)
{
    start_level();
    g.in_level = true;
    g.scores_path = "test_ahead_must_not_write_this";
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
    CHECK(headless_sound_lock_depth() == 0);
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
