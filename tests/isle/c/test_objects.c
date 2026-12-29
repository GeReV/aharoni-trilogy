/* Which objects are drawn, in which order and how. Picture n is made up: two pixels, n % 200 + 1 and n / 200 + 1. */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "isle/render/objects.h"
#include "tests/common/check.h"

enum {
    X = 100, /* where the objects stand, on the screen */
    Y = 80,
    PICTURE = 120,
    FLAG = 292,
    HIGHLIGHTED = 356
};

static const camera_t camera = {48, 23};
static renderer_t r;
static uint8_t expected[SCREEN_W * SCREEN_H];
static uint8_t picture_pixels[IMAGE_COUNT][2];
static images_t images;
static object_t objects[8]; /* number 1 is the one to draw */
static object_look_t look;

static void make_pictures(void)
{
    for (int i = 0; i < IMAGE_COUNT; i++) {
        image_view_t *view = &images.map[i].view;
        picture_pixels[i][0] = (uint8_t)(i % 200 + 1);
        picture_pixels[i][1] = (uint8_t)(i / 200 + 1);
        view->pixels = picture_pixels[i];
        view->stride = view->width = 2;
        view->height = 1;
    }
}

/* An unhurt object of the player's, in its first picture. */
static object_t *start(object_kind_t kind)
{
    object_t *object = &objects[1];

    render_init(&r);
    memset(expected, 0, sizeof expected);
    memset(objects, 0, sizeof objects);
    memset(&look, 0, sizeof look);
    look.turn = look.turn_mod4 = 1;
    object->kind = (int8_t)kind;
    object->x = (int16_t)(X + camera.x);
    object->y = (int16_t)(Y + camera.y);
    object->image = PICTURE;
    object->hp = 40;
    object->mode = MODE_READY;
    return object;
}

static void expect(int number, int x, int y, bool mirrored)
{
    uint8_t *to = &expected[y * SCREEN_W + x];

    to[mirrored ? 1 : 0] = picture_pixels[number][0];
    to[mirrored ? 0 : 1] = picture_pixels[number][1];
}

static bool is_drawn(void)
{
    object_draw(&r, &images, objects, 1, &look, camera);
    return memcmp(r.pages[0], expected, sizeof expected) == 0;
}

/* ---- which, and in which order ---- */

static bool is_seen(object_kind_t kind, int x, int y)
{
    int16_t order[MAX_OBJECTS];
    object_t *object = start(kind);

    object->x = (int16_t)x;
    object->y = (int16_t)y;
    return objects_in_view(objects, 1, camera, order) == 1 && order[0] == 1;
}

static void only_what_is_near_is_drawn(void)
{
    int left = camera.x - 32, right = camera.x + 352, top = camera.y, bottom = camera.y + 224;

    CHECK(is_seen(KIND_RUBBLE, left, top) && is_seen(KIND_HEALING, right, bottom));
    CHECK(!is_seen(KIND_FREE, left, top) && !is_seen(KIND_GONE, left, top) && !is_seen(KIND_HIDDEN, left, top));
    CHECK(!is_seen(KIND_ARCHER, left - 1, top) && !is_seen(KIND_ARCHER, right + 1, top));
    CHECK(!is_seen(KIND_ARCHER, left, top - 1) && !is_seen(KIND_ARCHER, left, bottom + 1));
}

static void equal_heights_come_in_the_originals_order(void)
{
    static const int16_t ys[5] = {5, 3, 5, 3, 5}, expected_order[5] = {2, 4, 3, 5, 1};
    static const camera_t corner = {0, 0};
    int16_t order[MAX_OBJECTS];

    start(KIND_ARCHER);

    for (int i = 0; i < 5; i++) {
        objects[i + 1].kind = KIND_ARCHER;
        objects[i + 1].x = 10;
        objects[i + 1].y = ys[i];
    }

    CHECK(objects_in_view(objects, 5, corner, order) == 5);
    CHECK(memcmp(order, expected_order, sizeof expected_order) == 0);
    CHECK(objects_in_view(objects, 0, corner, order) == 0);
}

/* ---- units ---- */

static void a_unit(void)
{
    object_t *object = start(KIND_ARCHER);

    object->frame = 3;
    expect(PICTURE + 3, X, Y, false);
    CHECK(is_drawn());

    object = start(KIND_ARCHER);
    object->facing = -1;
    expect(PICTURE, X, Y, true);
    CHECK(is_drawn());

    object = start(KIND_ARCHER);
    object->order = ORDER_TRAIN; /* inside a building */
    CHECK(is_drawn());
}

static void moves_aside(object_kind_t kind, object_mode_t mode, int facing, int by)
{
    object_t *object = start(kind);

    object->mode = (uint8_t)mode;
    object->facing = (int8_t)facing;
    expect(PICTURE, X + by, Y, facing < 0);
    CHECK(is_drawn());
}

static void fighting_units_stand_aside(void)
{
    moves_aside(KIND_PEASANT, MODE_FIGHTING, -1, 6);
    moves_aside(KIND_SPY, MODE_FIGHTING, 0, -4);
    moves_aside(KIND_ARCHER, MODE_STRIKING, -1, 10);
    moves_aside(KIND_ARCHER, MODE_STRIKING, 0, -10);
    moves_aside(KIND_SITE, MODE_FIGHTING, 0, 0);
    moves_aside(KIND_SITE, MODE_STRIKING, -1, 0);
}

static void flies_at(object_kind_t kind, int height, int up)
{
    start(kind)->extra.air.height = (int16_t)height;
    expect(PICTURE, X, Y - up, false);
    CHECK(is_drawn());
}

static void some_things_fly(void)
{
    flies_at(KIND_PARTICLE, 30, 30);
    flies_at(KIND_FIRE_BALL, 12, 12);
    flies_at(KIND_MISSILE, 30, 0);
}

static bool is_highlighted(object_kind_t kind, int resident, int turn_mod4, bool blink, int marked)
{
    start(kind)->extra.unit.resident = (int16_t)resident;
    look.turn_mod4 = turn_mod4;
    look.blink = blink;
    look.marked = marked;
    expect(PICTURE + HIGHLIGHTED, X, Y, false);
    return is_drawn();
}

static void units_are_highlighted(void)
{
    CHECK(is_highlighted(KIND_ARCHER, -1, 0, false, 0));
    CHECK(!is_highlighted(KIND_ARCHER, -1, 1, false, 0));
    CHECK(!is_highlighted(KIND_ARCHER, 0, 0, false, 0));
    CHECK(!is_highlighted(KIND_SITE, -1, 0, false, 0));
    CHECK(is_highlighted(KIND_ARCHER, 0, 1, true, 1));
    CHECK(!is_highlighted(KIND_ARCHER, 0, 1, true, 2));
    CHECK(!is_highlighted(KIND_ARCHER, 0, 1, false, 1));
}

/* ---- buildings and ships ---- */

static void has_a_flag(object_kind_t kind, int owner, int turn_mod4, int x, int y)
{
    object_t *object = start(kind);

    object->owner = (uint8_t)owner;
    object->mode = MODE_FIGHTING;
    look.turn = 2;
    look.turn_mod4 = turn_mod4;
    expect(PICTURE, X, Y, false);
    expect(owner * 178 + FLAG + turn_mod4, X + x, Y + y, false);
    CHECK(is_drawn());
}

static void buildings_have_flags(void)
{
    has_a_flag(KIND_HOME, OWNER_PLAYER, 0, 0, -1);
    has_a_flag(KIND_TEMPLE, OWNER_COMPUTER, 3, -1, -12);
    has_a_flag(KIND_HEALING, OWNER_COMPUTER, 1, 8, 16);
}

/* crack: the picture, or 0. The flag is over the building, or beside it. */
static bool has_crack(object_kind_t kind, int hp, int crack, int flag_x, int flag_y)
{
    start(kind)->hp = (int16_t)hp;
    expect(PICTURE, X, Y, false);
    expect(FLAG + 1, X + flag_x, Y + flag_y, false);

    if (crack != 0) {
        expect(crack, X, Y, false);
    }

    return is_drawn();
}

static void damaged_buildings_have_cracks(void)
{
    CHECK(has_crack(KIND_TEMPLE, 19, 16, -1, -12) && has_crack(KIND_TEMPLE, 20, 22, -1, -12));
    CHECK(has_crack(KIND_TEMPLE, 39, 22, -1, -12) && has_crack(KIND_TEMPLE, 40, 0, -1, -12));
    CHECK(has_crack(KIND_MONASTERY, 19, 16, -12, -1) && has_crack(KIND_WIND_MILL, 39, 22, -8, 12));
    CHECK(has_crack(KIND_HOME, 19, 0, 0, -1));
    CHECK(has_crack(KIND_STATUE, 19, 0, -4, -23));
    CHECK(has_crack(KIND_OIL, 10, 0, 8, 16));
}

static void ship(int facing, object_mode_t mode, const int flags[3][2])
{
    object_t *object = start(KIND_SHIP);

    object->facing = (int8_t)facing;
    object->mode = (uint8_t)mode;
    object->owner = OWNER_COMPUTER;
    look.turn = 7;
    look.turn_mod4 = 0; /* not what a ship's flags go by */
    expect(PICTURE, X, Y, facing < 0);

    for (int i = 0; flags != NULL && i < 3; i++) {
        expect(178 + FLAG + 3, X + flags[i][0], Y + flags[i][1], false);
    }

    CHECK(is_drawn());
}

static void ships_have_three_flags(void)
{
    static const int right[3][2] = {{22, -22}, {9, -10}, {35, -16}}, left[3][2] = {{33, -22}, {20, -16}, {46, -10}};

    ship(0, MODE_SAIL_IN, right);
    ship(-1, MODE_SAIL_IN, left);
    ship(0, MODE_SHIP_REAR, NULL);
}

/* The turn goes below 0 after 32767. The remainder is then below 0 too, and the flag is a picture before the first. */
static void late_flags(void)
{
    object_t *home = start(KIND_HOME);
    const image_view_t *view = &images.map[FLAG - 3].view;
    int found = 0;

    look.turn_mod4 = -3;
    home->owner = OWNER_PLAYER;
    object_draw(&r, &images, objects, 1, &look, camera);

    for (int i = 0; i < SCREEN_W * SCREEN_H - 1; i++) {
        found += r.pages[0][i] == view->pixels[0] && r.pages[0][i + 1] == view->pixels[1];
    }

    CHECK(found == 1);
    start(KIND_SHIP);
    look.turn = -5;
    object_draw(&r, &images, objects, 1, &look, camera);
}

static void numbers_without_a_picture(void)
{
    static const int numbers[] = {-1, -30000, IMAGE_COUNT, 32767};

    for (size_t i = 0; i < sizeof numbers / sizeof numbers[0]; i++) {
        start(KIND_HOME)->image = (int16_t)numbers[i];
        CHECK(is_drawn());
    }
}

int main(void)
{
    make_pictures();
    only_what_is_near_is_drawn();
    equal_heights_come_in_the_originals_order();
    a_unit();
    fighting_units_stand_aside();
    some_things_fly();
    units_are_highlighted();
    buildings_have_flags();
    damaged_buildings_have_cracks();
    ships_have_three_flags();
    late_flags();
    numbers_without_a_picture();
    return check_result();
}
