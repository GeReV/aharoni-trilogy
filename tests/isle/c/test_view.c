/* The record of an island's picture, and the pictures between two turns. */
#include "isle/game/object_table.h"
#include "isle/game/view.h"
#include "tests/isle/c/small_game.h"

enum {
    UNIT_IMAGE = 150,
    PART_COLOR = 230
};

static view_t from, to, between;
static renderer_t pages[2];

/* A map of 60x40 cells, two dragons far away, and the view at 80, 160. */
static void start(void)
{
    small_game_start(true);
    g.map.width = 60;
    g.map.height = 40;
    g.view_x = 10;
    g.view_y = 160;
    g.detail_level = 3;
    g.dragons[0].x = g.dragons[1].x = 8000;
    g.dragons[0].state = g.dragons[1].state = DRAGON_FLYING;

    for (int i = 0; i < 80; i++) {
        g.images.extra[i].view = small_square(PART_COLOR, 6, 6);
    }

    for (int i = 0; i < 256; i++) {
        small_assets.tiles.tiles[i] = small_square(i, 16, 16);
    }

    for (int i = 0; i < 60 * 40; i++) {
        g.map.cells[i] = (uint8_t)(i % 13);
    }
}

static object_t *add(object_kind_t kind, int x, int y)
{
    object_t *o = effect_new(&g, kind, UNIT_IMAGE, x, y);

    o->owner = OWNER_PLAYER;
    o->hp = 40;
    o->mode = MODE_READY;
    o->extra.unit.resident = 0;
    return o;
}

static bool same_pixels(const view_t *a, const view_t *b)
{
    view_draw(a, &small_assets, &g.images, &pages[0]);
    view_draw(b, &small_assets, &g.images, &pages[1]);
    return memcmp(pages[0].pages[0], pages[1].pages[0], sizeof pages[0].pages[0]) == 0;
}

static void test_ends(void)
{
    start();
    object_t *unit = add(KIND_PEASANT, 200, 260);
    object_t *piece = add(KIND_PARTICLE, 240, 300);

    piece->extra.air.height = 20;
    g.dragons[0].x = 220;
    g.dragons[0].y = 250;
    view_record(&g, &from);
    unit->x += 6;
    piece->extra.air.height = 14;
    g.dragons[0].x += 8;
    g.view_x++;
    g.view_y -= 5;
    view_record(&g, &to);
    CHECK(!same_pixels(&from, &to));
    view_between(&from, &to, 0, &between);
    CHECK(same_pixels(&from, &between));
    view_between(&from, &to, SLIDE_END, &between);
    CHECK(same_pixels(&to, &between));
    CHECK(between.objects[2].extra.air.height == 14);
}

static void test_halfway(void)
{
    start();
    object_t *unit = add(KIND_PEASANT, 200, 260);

    g.dragons[0].x = 200;
    g.dragons[0].y = 240;
    view_record(&g, &from);
    unit->x = 206;
    g.dragons[0].y = 232;
    g.view_x++;
    view_record(&g, &to);
    view_between(&from, &to, SLIDE_END / 2, &between);
    CHECK(between.objects[1].x == 203 && between.camera.x == 84);

    for (int i = 0; i < between.dragons[0].count; i++) {
        CHECK(between.dragons[0].y[i] == from.dragons[0].y[i] - 4);
        CHECK(between.dragons[0].shadow_y[i] == from.dragons[0].shadow_y[i] - 4);
    }
}

static void test_moves_with_the_view(void)
{
    start();
    object_t *unit = add(KIND_PEASANT, 200, 260);

    view_record(&g, &from);
    unit->x += 8;
    unit->y -= 7;
    g.view_x++;
    g.view_y -= 7;
    view_record(&g, &to);

    for (int progress = 0; progress <= SLIDE_END; progress++) {
        view_between(&from, &to, progress, &between);
        CHECK(between.objects[1].x - between.camera.x == 120 && between.objects[1].y - between.camera.y == 100);
    }
}

/* Where a thing is halfway when it goes so far. */
static int halfway_x(object_kind_t kind, int way)
{
    start();
    object_t *o = add(kind, 200, 260);

    view_record(&g, &from);
    o->x = (int16_t)(200 + way);
    view_record(&g, &to);
    view_between(&from, &to, SLIDE_END / 2, &between);
    return between.objects[1].x;
}

static void test_far(void)
{
    CHECK(halfway_x(KIND_PEASANT, 32) == 216);
    CHECK(halfway_x(KIND_PEASANT, 33) == 200);
    CHECK(halfway_x(KIND_MISSILE, 70) == 235);

    start();
    object_t *unit = add(KIND_PEASANT, 200, 260);

    view_record(&g, &from);
    unit->x += 6;
    g.view_y += 33;
    view_record(&g, &to);
    view_between(&from, &to, SLIDE_END / 2, &between);
    CHECK(between.objects[1].x == 200 && between.camera.y == 160);
}

static void change_serial(object_t *o)
{
    (void)o;
    g.serials[1] = ++g.next_serial;
}

static void go_inside(object_t *o)
{
    o->order = ORDER_TRAIN;
}

static void turn_round(object_t *o)
{
    o->facing = -1;
}

static bool stands(object_kind_t kind, void (*change)(object_t *o))
{
    start();
    object_t *o = add(kind, 200, 260);

    view_record(&g, &from);
    o->x += 10;
    change(o);
    view_record(&g, &to);
    view_between(&from, &to, SLIDE_END / 2, &between);
    bool there = between.objects[1].x == 200;

    view_between(&to, &from, SLIDE_END / 2, &between);
    return there && between.objects[1].x == 210;
}

static bool dragon_stands(dragon_state_t before, dragon_state_t after)
{
    start();
    g.dragons[0].x = 200;
    g.dragons[0].y = 240;
    g.dragons[0].state = (uint8_t)before;
    view_record(&g, &from);
    g.dragons[0].x = 210;
    g.dragons[0].state = (uint8_t)after;
    view_record(&g, &to);
    view_between(&from, &to, SLIDE_END / 2, &between);
    return between.dragons[0].x[0] == 200;
}

static void test_not_the_same(void)
{
    CHECK(stands(KIND_PEASANT, change_serial));
    CHECK(stands(KIND_PEASANT, go_inside));
    CHECK(stands(KIND_SHIP, turn_round));
    CHECK(!stands(KIND_PEASANT, turn_round));
    CHECK(dragon_stands(DRAGON_BEATEN, DRAGON_RISING));
    CHECK(dragon_stands(DRAGON_BEATEN, DRAGON_RESTING));
    CHECK(!dragon_stands(DRAGON_FLYING, DRAGON_FIGHTING));
}

static void test_order_is_kept(void)
{
    start();
    object_t *a = add(KIND_PEASANT, 200, 260), *b = add(KIND_PEASANT, 204, 260);

    add(KIND_PEASANT, 208, 156); /* above the view */
    a = &g.objects[1];
    view_record(&g, &from);
    CHECK(from.order_count == 2);
    a->y += 3;
    b->y -= 3;
    g.view_y -= 8;
    view_record(&g, &to);

    for (int progress = 0; progress < SLIDE_END; progress += 16) {
        view_between(&from, &to, progress, &between);
        int above = between.camera.y <= 156 ? 1 : 0;

        CHECK(between.order_count == 2 + above && (above == 0 || between.order[0] == 3));
        CHECK(between.order[above] == from.order[0] && between.order[above + 1] == from.order[1]);
    }
}

static void test_serials(void)
{
    object_model_t model = {KIND_PEASANT, UNIT_IMAGE, 200, 260, OWNER_PLAYER, 10, 1, false};

    start();
    object_new(&g, &model);
    object_new(&g, &model);
    CHECK(g.serials[1] != 0 && g.serials[2] != 0 && g.serials[1] != g.serials[2]);
    uint32_t old = g.serials[1], other = g.serials[2];

    object_init(&g, 1, &model);
    CHECK(g.serials[1] != old && g.serials[1] != other && g.serials[2] == other);
    old = g.serials[1];
    objects_renew(&g);
    CHECK(g.serials[1] > old && g.serials[2] > old && g.serials[1] != g.serials[2]);
}

int main(void)
{
    test_ends();
    test_halfway();
    test_moves_with_the_view();
    test_far();
    test_not_the_same();
    test_order_is_kept();
    test_serials();
    return check_result();
}
