/* Faster movement: where the board and the view are in the pictures, and what the rules make of it. */
#include "skate/game/quick.h"

#include <stdio.h>
#include <stdlib.h>

#include "host/headless/host_headless.h"
#include "host/host.h"
#include "skate/game/hint.h"
#include "skate/game/level.h"
#include "skate/game/motion.h"
#include "skate/game/player.h"
#include "skate/game/wait.h"
#include "tests/common/check.h"
#include "tests/skate/c/small_level.h"

enum {
    SETTLED = 8,
    GROUND_IDS = 10, /* the tiles of set_ground */
    NO_GROUND = 0,
    SURFACE = FLOOR_Y + 1, /* of the floor */
    MAP_WIDTH = 160,
    MAP_HEIGHT = 30,
    ACTOR = 1
};

/* What the pictures showed. */
typedef struct seen {
    int count;
    int x, y, view_x, view_y;         /* the board's and the view's place in the last picture, in the map */
    int back, view_back;              /* pixels moved against "forward", added up */
    int widest, widest_view, highest; /* the most between two pictures */
    bool uneven;                      /* off the line from the first moving picture by more than 2 pixels */
    int first_x;
    uint32_t first_time;
    bool others_slide;
    bool sinks, rises_again;
} seen_t;

static seen_t seen;
static int forward;
static bool (*after_update)(void);

static int max_of(int a, int b)
{
    return a > b ? a : b;
}

static int between(int from, int to, int progress)
{
    return to + (from - to) * (SLIDE_END - progress) / SLIDE_END;
}

static int slide_progress(const motion_t *m)
{
    int32_t passed = (int32_t)(host_time_ms() - m->start_ms);
    int32_t length = (int32_t)(m->end_ms - m->start_ms);

    if (passed <= 0) {
        return 0;
    }

    return passed < length ? (int)(passed * SLIDE_END / length) : SLIDE_END;
}

static void note_line(uint32_t now, int x)
{
    if (seen.first_time == 0) {
        if (x != seen.x) {
            seen.first_time = now;
            seen.first_x = x;
        }

        return;
    }

    int expected = seen.first_x + forward * (int)((now - seen.first_time) * 8 / 110);
    seen.uneven |= abs(x - expected) > 2;
}

/* Does the screen show the same as in the last picture? Below the sign of the mode keys. */
static bool screen_stays(void)
{
    enum {
        BELOW_SIGN = 40
    };

    static uint8_t last[SCREEN_W * (PLAYFIELD_H - BELOW_SIGN)];
    const uint8_t *now = headless_last_pixels() + (size_t)SCREEN_W * BELOW_SIGN;
    bool same = memcmp(last, now, sizeof last) == 0;

    memcpy(last, now, sizeof last);
    return same;
}

static void note_picture(void)
{
    bool stays = screen_stays();
    const motion_t *m = &g.motion;
    const slide_t *s = &m->slide;
    int progress = slide_progress(m);
    uint32_t now = host_time_ms();
    int x = 0;
    int y = 0;

    if (!m->active && stays && seen.count > 0) {
        return;
    }

    if (!m->active) { /* the shown page: what the last update recorded */
        static slide_t page;
        slide_stay(&page, picture_finished(&g.pictures, 0));
        s = &page;
    }

    for (int i = 0; i < s->to.count; i++) {
        const picture_item_t *item = &s->to.items[i];

        if (item->id == ID_PLAYER) {
            x = between(s->from_x[i], item->x, progress) - item->origin_x;
            y = between(s->from_y[i], item->y, progress) - item->origin_y;
        } else if (item->id != ID_ARM) {
            seen.others_slide |= s->from_x[i] != item->x || s->from_y[i] != item->y;
        }
    }

    int view_x = between(s->from_camera.x, s->to.camera.x, progress);
    int view_y = between(s->from_camera.y, s->to.camera.y, progress);

    if (seen.count++ > 0) {
        int step = (x - seen.x) * forward;
        int view_step = (view_x - seen.view_x) * forward;

        seen.back += max_of(0, -step);
        seen.view_back += max_of(0, -view_step);
        seen.widest = max_of(seen.widest, abs(step));
        seen.widest_view = max_of(seen.widest_view, abs(view_step));
        seen.highest = max_of(seen.highest, abs(y - seen.y));
        seen.sinks |= y > seen.y;
        seen.rises_again |= y < seen.y && seen.sinks;
        note_line(now, x);
    }

    seen.x = x;
    seen.y = y;
    seen.view_x = view_x;
    seen.view_y = view_y;
}

static bool was_never_back(void)
{
    return seen.back == 0 && seen.view_back == 0;
}

/* Forgets all but the last picture. */
static void look_again(void)
{
    const seen_t last = seen;

    memset(&seen, 0, sizeof seen);
    seen.count = 1;
    seen.x = last.x;
    seen.y = last.y;
    seen.view_x = last.view_x;
    seen.view_y = last.view_y;
}

static void play(int updates)
{
    for (int i = 0; i < updates; i++) {
        level_begin_update(&g);
        g.in_level = true;
        wait_show_page(&g);
        g.in_level = false;

        if (after_update != NULL && !after_update()) {
            return;
        }

        CHECK(!level_finish_update(&g));
    }
}

static void down(uint8_t key, uint32_t delay)
{
    headless_push(HOST_EVENT_KEY_DOWN, key, delay);
}

static void up(uint8_t key, uint32_t delay)
{
    headless_push(HOST_EVENT_KEY_UP, key, delay);
}

/* ---- ground ---- */

/* A half's height: none, 3 or 11. */
static int half_code(int surface, int row)
{
    if (surface == NO_GROUND || surface / TILE_SIZE != row) {
        return 0;
    }

    return surface % TILE_SIZE == 12 ? 1 : 2;
}

/* The ground's surface in every column of 8 pixels, at 4 or 12 past a multiple of 16. */
static void set_ground(int (*surface_at)(int column))
{
    static const uint8_t kinds[] = {0, TER_GROUND | 3, TER_GROUND | 11};

    set_map(MAP_WIDTH, MAP_HEIGHT, 0, 0);
    memset(g.map.cells, 0, sizeof g.map.cells);

    for (int id = 0; id < 9; id++) {
        g.tile_attributes[GROUND_IDS + id].half[0] = kinds[id / 3];
        g.tile_attributes[GROUND_IDS + id].half[1] = kinds[id % 3];
    }

    for (int tile = 0; tile < MAP_WIDTH; tile++) {
        for (int row = 0; row < MAP_HEIGHT; row++) {
            int id = half_code(surface_at(tile * 2), row) * 3 + half_code(surface_at(tile * 2 + 1), row);

            if (id != 0) {
                g.map.cells[tile * MAP_HEIGHT + row] = (uint8_t)(GROUND_IDS + id);
            }
        }
    }
}

static int level_ground(int column)
{
    (void)column;
    return SURFACE;
}

static int raised(int up_by)
{
    int most = up_by < 8 ? up_by : 8;
    return SURFACE - 8 * max_of(0, most);
}

/* From column 144: 45 degrees up for 64 pixels, level, and down again. */
static int hill(int column)
{
    return raised(column < 156 ? column - 143 : 167 - column);
}

/* Up by 8 every other column. */
static int gentle_hill(int column)
{
    return raised(column < 160 ? (column - 142) / 2 : (177 - column) / 2);
}

static int step_down(int column)
{
    return column >= 126 && column < 146 ? SURFACE : SURFACE + 48;
}

/* 45 degrees up, and then nothing for a while. */
static int ramp(int column)
{
    return column < 152 ? raised(column - 143) : SURFACE + 48;
}

static int drop; /* pixels */

static int cliff(int column)
{
    return column < 146 ? SURFACE : SURFACE + drop;
}

typedef enum place {
    LEVEL_GROUND,
    HILL,
    GENTLE_HILL,
    EDGE,
    RAMP,
    CLIFF,
    WALL,
    PLACES
} place_t;

static void build(place_t place)
{
    static int (*const grounds[])(int) = {level_ground, hill, gentle_hill, step_down, ramp, cliff, level_ground};

    set_ground(grounds[place]);

    if (place == WALL) {
        g.tile_attributes[1].half[0] = g.tile_attributes[1].half[1] = TER_WALL | 15;

        for (int row = 0; row < 7; row++) {
            g.map.cells[60 * MAP_HEIGHT + row] = g.map.cells[74 * MAP_HEIGHT + row] = 1;
        }
    }
}

static void start_facing(place_t place, int dir)
{
    start_level();
    build(place);
    g.smooth = true;
    g.quick.playing = true;
    g.detail = 0;
    g.sound_at_ms = host_time_ms();
    after_update = NULL;

    if (dir < 0) {
        g.player.state = PS_RIDE_LEFT;
        g.player.facing = -8;
        g.player.x = place == HILL || place == GENTLE_HILL ? 1480 : START_X + 40;
        g.scr_x = (int16_t)(g.player.x / 8 - 19);
    }

    forward = dir;
    memset(&seen, 0, sizeof seen);
    headless_set_refresh_rate(0);
    motion_set_frame_rate(&g, 60);
    headless_set_time_limit(host_time_ms() + 600000);
    headless_on_present(note_picture);
    play(SETTLED);
    look_again();
}

static uint8_t ahead_key(void)
{
    return forward > 0 ? SC_RIGHT : SC_LEFT;
}

static uint8_t back_key(void)
{
    return forward > 0 ? SC_LEFT : SC_RIGHT;
}

/* ---- riding ---- */

static void test_rides_evenly(void)
{
    for (int dir = -1; dir <= 1; dir += 2) {
        start_facing(LEVEL_GROUND, dir);
        down(ahead_key(), 35);
        play(30);
        CHECK(!seen.uneven && seen.widest == 2 && seen.widest_view <= 2 && seen.back == 0 && seen.view_back == 0);
        CHECK(abs(g.player.x - (dir > 0 ? START_X : START_X + 40)) >= 224);
        CHECK(abs(abs(seen.x - seen.view_x) - (dir > 0 ? 22 * 8 : 16 * 8)) <= 8);
    }
}

/* As fast as the updates, however slow the display is. */
static void test_slow_displays(void)
{
    static const unsigned rates[] = {60, 40, 30, 25, 24, 20};

    for (int i = 0; i < (int)(sizeof rates / sizeof rates[0]); i++) {
        start_facing(LEVEL_GROUND, -1);
        g.player.x = 2200;
        g.scr_x = (int16_t)(g.player.x / 8 - 19);
        headless_set_refresh_rate(rates[i]);
        down(SC_LEFT, 0);
        play(5);
        int x = g.player.x;
        play(100);
        CHECK(abs((x - g.player.x) / 8 - 100) <= 2);
        headless_set_refresh_rate(0);
    }
}

static void test_answers_at_once(void)
{
    for (uint32_t delay = 0; delay < 110; delay += 10) {
        start_facing(LEVEL_GROUND, 1);
        uint32_t pressed = host_time_ms() + delay;
        down(SC_RIGHT, delay);
        play(3);
        CHECK(seen.first_time >= pressed && seen.first_time - pressed <= 25);
    }
}

static void ride_and_let_go(place_t place, int dir)
{
    for (uint32_t delay = 0; delay < 110; delay += 10) {
        for (uint32_t hold = 20; hold <= 420; hold += 50) {
            start_facing(place, dir);
            down(ahead_key(), delay);
            up(ahead_key(), delay + hold);
            play(7);
            CHECK(seen.back == 0 && seen.view_back == 0 && seen.first_time != 0);
        }

        start_facing(place, dir);
        down(ahead_key(), 0);
        play(9);
        up(ahead_key(), delay);
        play(6);
        CHECK(seen.back == 0 && seen.view_back == 0);
    }
}

static void test_never_pulled_back(void)
{
    drop = 96;

    for (int place = LEVEL_GROUND; place < PLACES; place++) {
        ride_and_let_go((place_t)place, 1);
        ride_and_let_go((place_t)place, -1);
    }
}

/* A tap moves the board by one column, whenever it comes. */
static void test_a_tap_is_one_column(void)
{
    for (uint32_t delay = 0; delay < 110; delay += 5) {
        for (uint32_t hold = 5; hold <= 45; hold += 20) {
            start_facing(LEVEL_GROUND, 1);
            down(SC_RIGHT, delay);
            up(SC_RIGHT, delay + hold);
            play(5);
            CHECK(g.player.x == START_X + 8 && seen.x == START_X + 8);
        }
    }
}

enum {
    SHOT = 20,
    SHOT_SPEED = 28
};

static int shot_x; /* in the first picture */
static int shot_off; /* the line, in the last one */
static uint32_t shot_time;
static bool shot_uneven;

static void note_shot(void)
{
    const motion_t *m = &g.motion;

    note_picture();

    for (int i = 0; i < m->slide.to.count; i++) {
        const picture_item_t *item = &m->slide.to.items[i];

        if (item->id == g.actors[SHOT].serial) {
            int x = between(m->slide.from_x[i], item->x, slide_progress(m));
            uint32_t now = host_time_ms();

            if (shot_time == 0) {
                shot_x = x;
                shot_time = now;
                shot_off = 0;
            }

            int off = x - shot_x - (int)(now - shot_time) * SHOT_SPEED / 110;
            shot_uneven |= abs(off - shot_off) > 1; /* a slow drift is the clocks' difference; a jerk is not */
            shot_off = off;
        }
    }
}

/* The skater's steps do not disturb what else is on its way. */
static void test_others_stay_even(void)
{
    start_facing(LEVEL_GROUND, 1);
    actor_t *a = &g.actors[SHOT];
    a->kind = KIND_PROJECTILE;
    a->sprite = 1;
    a->hp = 1;
    a->count = 1;
    a->layer = 2;
    a->x = START_X - 60;
    a->y = 60;
    a->vx = SHOT_SPEED;
    a->serial = game_new_serial(&g);
    shot_time = 0;
    shot_uneven = false;
    headless_on_present(note_shot);
    down(SC_RIGHT, 35);
    play(7);
    CHECK(shot_time != 0 && !shot_uneven && a->x > START_X + 60);
}

/* Something else, a hint for one, has moved the view. */
static bool move_view(void)
{
    g.scr_x = (int16_t)(g.scr_x + 3);
    g.scr_y = 20;
    after_update = NULL;
    return true;
}

static void test_view_moved_by_others(void)
{
    start_facing(LEVEL_GROUND, 1);
    int view_x = seen.view_x;
    after_update = move_view;
    play(2);
    CHECK(seen.view_x == view_x + 24 && seen.view_y >= 12);
}

typedef struct wheels {
    int16_t y, y2;
    bool set;
} wheels_t;

static wheels_t wheels[2][MAP_WIDTH * 2];
static bool wheels_differ;

static bool note_wheels(void)
{
    const player_t *p = &g.player;
    wheels_t *w = &wheels[g.original][p->x / 8];

    if (p->state == PS_RIDE_LEFT || p->state == PS_RIDE_RIGHT) {
        wheels_differ |= w->set && (w->y != p->y || w->y2 != p->y2);
        w->y = p->y;
        w->y2 = p->y2;
        w->set = true;
    }

    return true;
}

static void test_heights_are_the_originals(void)
{
    static const place_t places[] = {HILL, GENTLE_HILL};

    for (int i = 0; i < 4; i++) {
        int dir = i % 2 == 0 ? 1 : -1;
        int both = 0;
        memset(wheels, 0, sizeof wheels);
        wheels_differ = false;

        for (int original = 0; original < 2; original++) {
            start_facing(places[i / 2], dir);
            g.original = original != 0;
            after_update = note_wheels;
            down(ahead_key(), 0);
            play(55);
        }

        for (int column = 0; column < MAP_WIDTH * 2; column++) {
            const wheels_t *a = &wheels[0][column];
            const wheels_t *b = &wheels[1][column];

            if (a->set && b->set) {
                both++;
                CHECK(a->y == b->y && a->y2 == b->y2);
            }
        }

        CHECK(both > 40 && !wheels_differ);
    }
}

static int lift;
static bool left_the_lift;

static bool move_lift(void)
{
    actor_t *a = &g.actors[ACTOR];

    left_the_lift |= g.player.state != PS_RIDE_RIGHT || abs(g.player.y - (a->y - 1)) > 4;
    lift++;
    a->y = (int16_t)(a->y + (lift / 12 % 2 == 0 ? -4 : 4));
    g.actors[ACTOR + 1].y = a->y;
    return true;
}

static void test_carried(void)
{
    start_facing(LEVEL_GROUND, 1);
    set_ground(step_down);
    lift = 0;
    left_the_lift = false;

    for (int i = 0; i < 3; i++) {
        actor_t *a = &g.actors[ACTOR + i];
        memset(a, 0, sizeof *a);
        a->kind = KIND_STATIC;
        a->contact = TER_GROUND;
        a->sprite = 1;
        a->x = (int16_t)(START_X + 16 * i);
        a->y = SURFACE;
    }

    after_update = move_lift;
    play(400);
    CHECK(!left_the_lift && seen.highest <= 4);
}

static void test_smooth_off(void)
{
    start_facing(LEVEL_GROUND, 1);
    g.smooth = false;
    play(1);
    look_again();
    down(SC_RIGHT, 35);
    play(30);
    CHECK(!seen.others_slide && !seen.uneven && seen.widest == 2 && seen.widest_view <= 2);
    CHECK(seen.back == 0 && seen.view_back == 0 && g.player.x >= START_X + 224);

    /* switching it on and off in the middle of an update */
    for (uint32_t delay = 5; delay < 110; delay += 10) {
        down(SC_F8, delay);
        play(2);
        CHECK(!seen.uneven && seen.widest == 2 && seen.back == 0);
    }
}

static void test_turning(void)
{
    for (int dir = -1; dir <= 1; dir += 2) {
        for (uint32_t delay = 0; delay < 110; delay += 5) {
            start_facing(LEVEL_GROUND, dir);
            down(ahead_key(), 0);
            play(20);
            CHECK(seen.widest_view > 0);
            down(back_key(), delay);
            up(ahead_key(), delay + 10);
            play(5);
            CHECK(seen.view_back == 0 && seen.back == 0 && seen.widest <= 2);
        }
    }
}

/* ---- in the air ---- */

typedef struct flight {
    bool flew, landed, killed, hung;
    int from_x, to_x; /* the last column before it took off, and the one where it landed */
    int top;
    int turns;
    uint8_t state;
    uint32_t took_off, landed_at;
} flight_t;

static flight_t flown;

static void note_flight(void)
{
    const player_t *p = &g.player;
    bool in_air = p->state == PS_AIR_LEFT || p->state == PS_AIR_RIGHT;

    note_picture();
    flown.killed |= p->state == PS_KILLED;
    flown.hung |= p->state == PS_HANG;
    flown.turns += in_air && flown.flew && p->state != flown.state;
    flown.state = p->state;

    if (in_air && !flown.flew) {
        flown.flew = true;
        flown.top = p->y;
        flown.took_off = host_time_ms();
    }

    if (!in_air && !flown.flew) {
        flown.from_x = p->x;
    }

    if (in_air && p->y < flown.top) {
        flown.top = p->y;
    }

    if (flown.flew && !in_air && !flown.landed) {
        flown.landed = true;
        flown.to_x = p->x;
        flown.landed_at = host_time_ms();
    }
}

static void watch_flight(bool original)
{
    memset(&flown, 0, sizeof flown);
    flown.from_x = g.player.x;
    look_again();
    g.original = original;
    headless_on_present(note_flight);
}

static void jump(int dir, bool riding, bool original, uint32_t delay)
{
    /* where the original's board leaves a column, the player's already is the next one */
    int way = original ? 104 : 96;

    start_facing(LEVEL_GROUND, dir);

    if (riding) {
        down(ahead_key(), 0);
        play(6);
    }

    watch_flight(original);
    uint32_t pressed = host_time_ms() + delay;
    down(SC_Z, delay);
    up(SC_Z, delay + (original ? 130 : 10));
    play(16);
    CHECK(flown.landed && FLOOR_Y - flown.top == 42 && g.player.y == FLOOR_Y);
    CHECK((flown.to_x - flown.from_x) * dir == (riding ? way : 0));

    if (!original) {
        CHECK(flown.took_off - pressed <= (riding ? 80u : 25u));
        CHECK(seen.back == 0 && seen.view_back == 0 && !seen.rises_again && seen.widest <= 2);
    }
}

static void test_jumps_like_the_original(void)
{
    for (int i = 0; i < 8; i++) {
        for (uint32_t delay = 0; delay < 110; delay += 10) {
            jump(i % 2 == 0 ? 1 : -1, i % 4 >= 2, i >= 4, delay);
        }
    }
}

/* The board leaves a slope from where it is. */
static void test_jumps_from_a_slope(void)
{
    for (int dir = -1; dir <= 1; dir += 2) {
        for (uint32_t delay = 0; delay < 220; delay += 10) {
            start_facing(HILL, dir);
            down(ahead_key(), 0);
            play(dir > 0 ? 12 : 9);
            look_again();
            down(SC_Z, delay);
            up(SC_Z, delay + 20);
            play(6);
            CHECK(seen.widest <= 2 && seen.highest <= 5 && seen.back == 0);
        }
    }
}

static uint32_t fall_time(bool original)
{
    start_facing(CLIFF, 1);
    watch_flight(original);
    down(SC_RIGHT, 0);

    for (int i = 0; i < 60 && !flown.killed; i++) {
        play(1);
    }

    CHECK(flown.killed);
    return flown.landed_at - flown.took_off;
}

/* An update moves the skater by 16 pixels at most. */
static void test_long_fall(void)
{
    drop = 352;
    int longer = (int)(fall_time(false) - fall_time(true));
    CHECK(abs(longer) <= 110);
}

/* With both keys down the original turns at every update. */
static void test_both_keys_in_the_air(void)
{
    start_facing(LEVEL_GROUND, 1);
    watch_flight(false);
    down(SC_Z, 0);
    up(SC_Z, 20);
    down(SC_RIGHT, 100);
    down(SC_LEFT, 100);
    play(10);
    CHECK(flown.turns >= 6 && flown.turns <= 10);
}

/* Off a ramp or a cliff at every phase of the updates: as high, as far, and as deadly as in the original. */
static void fly_off(place_t place, int updates)
{
    flight_t real;
    int real_y;

    start_facing(place, 1);
    watch_flight(true);
    down(SC_RIGHT, 0);
    play(updates);
    real = flown;
    real_y = g.player.y;
    CHECK(real.flew && (real.landed || real.killed));

    for (uint32_t delay = 0; delay < 110; delay += 10) {
        start_facing(place, 1);
        watch_flight(false);
        down(SC_RIGHT, delay);
        play(updates);
        CHECK(flown.top == real.top && flown.killed == real.killed);
        CHECK(flown.killed || (flown.to_x == real.to_x && g.player.y == real_y));
        CHECK(flown.killed || (seen.back == 0 && seen.view_back == 0 && seen.widest <= 2));
    }
}

static void test_flights(void)
{
    static const int drops[] = {48, 80, 112, 144, 176, 192, 208, 240};
    int kills = 0;

    fly_off(RAMP, 45);

    for (int i = 0; i < 8; i++) {
        drop = drops[i];
        fly_off(CLIFF, 34);
        kills += flown.killed;
    }

    CHECK(kills > 0 && kills < 8);
}

static void put_hang(void)
{
    g.tile_attributes[2].half[0] = g.tile_attributes[2].half[1] = TER_HANG | 3;
    g.map.cells[72 * MAP_HEIGHT + 2] = 2;
}

static bool grabs(int start, bool riding, bool original, uint32_t delay)
{
    start_facing(LEVEL_GROUND, 1);
    put_hang();
    g.player.x = (int16_t)(START_X + start);
    play(1);
    watch_flight(original);
    down(SC_X, 0);

    if (riding) {
        down(SC_RIGHT, 0);
    }

    down(SC_Z, delay);
    up(SC_Z, delay + 130);
    play(14);
    CHECK(!flown.hung || g.player.y == 43);
    return flown.hung;
}

static void test_grabs_a_ledge(void)
{
    int grabbed = 0;

    for (int start = -80; start <= 80; start += 8) {
        for (int riding = 0; riding < 2; riding++) {
            if (!grabs(start, riding != 0, true, 0)) {
                continue;
            }

            grabbed++;
            CHECK(grabs(start, riding != 0, false, 0));
        }
    }

    CHECK(grabbed >= 4);
}

static void test_turns_in_the_air(void)
{
    for (int dir = -1; dir <= 1; dir += 2) {
        for (uint32_t delay = 0; delay < 220; delay += 10) {
            start_facing(LEVEL_GROUND, dir);
            down(ahead_key(), 0);
            down(SC_Z, 300);
            up(SC_Z, 340);
            play(5);
            up(ahead_key(), delay);
            down(back_key(), delay);
            play(3);
            CHECK(g.player.state == (dir > 0 ? PS_AIR_LEFT : PS_AIR_RIGHT) || g.player.y == FLOOR_Y);
            CHECK(seen.widest <= 2 && !seen.rises_again);
            play(12);
            CHECK(g.player.y == FLOOR_Y);
        }
    }
}

static void test_switching_in_the_air(void)
{
    static const uint8_t keys[] = {SC_F8, SC_F9};

    for (int i = 0; i < 2; i++) {
        for (uint32_t delay = 0; delay < 600; delay += 25) {
            start_facing(LEVEL_GROUND, 1);
            down(SC_RIGHT, 0);
            play(5);
            down(SC_Z, 20);
            up(SC_Z, 60);
            down(keys[i], delay);
            down(keys[i], delay + 350);
            play(9);
            up(SC_RIGHT, 0);
            play(12);

            if (keys[i] == SC_F8) {
                CHECK(seen.widest <= 4 && seen.widest_view <= 4 && seen.highest <= 5);
            } else { /* the shown page is up to two columns old, and the original's update adds one */
                CHECK(seen.widest <= 24 && seen.widest_view <= 16 && seen.highest <= 24);
                CHECK(was_never_back());
            }

            CHECK(g.player.y == FLOOR_Y && !g.keys.down[SC_Z] && !g.keys.down[SC_RIGHT]);
        }
    }
}

static bool kill(void)
{
    player_kill(&g);
    after_update = NULL;
    return true;
}

static bool show_hint(void)
{
    down(SC_ENTER, 900);
    down(SC_ENTER, 1800);
    down(SC_ENTER, 2700);
    hint_show(&g, 1110, 110, 2);
    after_update = NULL;
    return true;
}

static void test_interrupted(void)
{
    static bool (*const events[])(void) = {NULL, kill, show_hint};

    for (int i = 0; i < 6; i++) {
        for (uint32_t delay = 0; delay < 110; delay += 10) {
            start_facing(LEVEL_GROUND, 1);
            down(SC_RIGHT, delay); /* the steps' phase */
            play(10);

            if (i >= 3) {
                down(SC_Z, 0);
                up(SC_Z, 40);
                play(3);
            }

            look_again();
            after_update = events[i % 3];

            if (i % 3 == 0) {
                down(SC_F1, 30);
                down(SC_S, 700);
            }

            play(2);
            CHECK(seen.widest <= 8 && seen.widest_view <= 10 && seen.highest <= 16);
            CHECK(i % 3 != 0 || was_never_back());

            if (i % 3 == 1) {
                CHECK(g.player.state == PS_KILLED && seen.view_back == 0);
            }
        }
    }
}

/* The level fades out with the picture that was on the screen. */
static void test_level_ends(void)
{
    for (int smooth = 0; smooth < 2; smooth++) {
        for (uint32_t delay = 0; delay < 110; delay += 5) {
            start_facing(LEVEL_GROUND, 1);
            g.smooth = smooth != 0;
            down(SC_RIGHT, delay);
            play(9);
            look_again();
            wait_fade_out(&g, 1, 236);
            CHECK(seen.widest == 0 && seen.widest_view == 0 && seen.highest == 0);
            wait_fade_in(&g, 1, 236); /* of the menu, say */
            CHECK(memcmp(headless_last_pixels(), render_shown_pixels(&g.renderer), (size_t)SCREEN_W * SCREEN_H) == 0);
        }
    }
}

int main(void)
{
    host_set_picture_size(SCREEN_W, SCREEN_H);
    test_rides_evenly();
    test_slow_displays();
    test_answers_at_once();
    test_never_pulled_back();
    test_a_tap_is_one_column();
    test_others_stay_even();
    test_view_moved_by_others();
    test_heights_are_the_originals();
    test_carried();
    test_smooth_off();
    test_turning();
    test_jumps_like_the_original();
    test_jumps_from_a_slope();
    test_long_fall();
    test_both_keys_in_the_air();
    test_flights();
    test_grabs_a_ledge();
    test_turns_in_the_air();
    test_switching_in_the_air();
    test_interrupted();
    test_level_ends();
    return check_result();
}
