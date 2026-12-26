/* Smooth motion in a small level with the game's real rules: what the player sees after pressing a key, and when. */
#include "skate/game/motion.h"

#include <stdio.h>
#include <stdlib.h>

#include "host/headless/host_headless.h"
#include "host/host.h"
#include "skate/game/flight.h"
#include "skate/game/hint.h"
#include "skate/game/level.h"
#include "skate/game/wait.h"
#include "tests/common/check.h"
#include "tests/skate/c/small_level.h"

enum {
    BELOW_SIGN = 40 * SCREEN_W, /* the sign that the mode keys show ends above */
    PLAYFIELD_PIXELS = PLAYFIELD_H * SCREEN_W,
    SETTLED = 8,
    MAX_PICTURES = 20000
};

typedef struct seen {
    uint32_t time;
    int update;
    bool classic; /* it is the shown page itself */
    bool still;   /* the same as the picture before it */
    bool moved;   /* it is not as it was when the key went down */
} seen_t;

static seen_t pictures[MAX_PICTURES];
static int seen_count;
static int update;
static uint8_t rest[SCREEN_W * SCREEN_H];
static bool bad_panel, streak, too_far;
static uint32_t slide_end_ms; /* of the last picture's slide */
static int widest_view_step; /* more than this in one slide of the view is a streak */

/* A slide is one update's move, whatever keys change its course. */
static void check_slides(const slide_t *slide)
{
    for (int i = 0; i < slide->to.count; i++) {
        const picture_item_t *item = &slide->to.items[i];
        too_far |= abs(slide->from_x[i] - item->x) > MAX_SLIDE_PIXELS;
        too_far |= abs(slide->from_y[i] - item->y) > MAX_SLIDE_PIXELS;
    }
}

static void note_picture(void)
{
    const uint8_t *last = headless_last_pixels();
    const uint8_t *page = render_shown_pixels(&g.renderer);
    const slide_t *slide = &g.motion.slide;
    static uint8_t before[SCREEN_W * SCREEN_H];

    bad_panel |= memcmp(last + PLAYFIELD_PIXELS, page + PLAYFIELD_PIXELS, SCREEN_W * SCREEN_H - PLAYFIELD_PIXELS) != 0;
    streak |= g.motion.active && (abs(slide->to.camera.x - slide->from_camera.x) > widest_view_step ||
                                  abs(slide->to.camera.y - slide->from_camera.y) > widest_view_step);

    if (g.motion.active) {
        slide_end_ms = g.motion.end_ms;
        check_slides(slide);
    }

    if (seen_count < MAX_PICTURES) {
        seen_t *p = &pictures[seen_count++];
        p->time = host_time_ms();
        p->update = update;
        p->classic = memcmp(last + BELOW_SIGN, page + BELOW_SIGN, SCREEN_W * SCREEN_H - BELOW_SIGN) == 0;
        p->still = memcmp(last + BELOW_SIGN, before + BELOW_SIGN, SCREEN_W * SCREEN_H - BELOW_SIGN) == 0;
        p->moved = memcmp(last + BELOW_SIGN, rest + BELOW_SIGN, PLAYFIELD_PIXELS - BELOW_SIGN) != 0;
    }

    memcpy(before, last, sizeof before);
}

static void set_rate(unsigned fps, unsigned refresh)
{
    headless_set_refresh_rate(refresh);
    motion_set_frame_rate(&g, fps);
}

static void start(void)
{
    start_level();
    g.smooth = true;
    set_rate(30, 0);
    headless_set_time_limit(host_time_ms() + 600000);
    headless_on_present(note_picture);
    seen_count = 0;
    update = 0;
    bad_panel = streak = too_far = false;
    widest_view_step = 8;
}

static void play(int updates)
{
    for (int i = 0; i < updates; i++) {
        level_begin_update(&g);
        update++;
        g.in_level = true;
        wait_show_page(&g);
        g.in_level = false;
        CHECK(!level_finish_update(&g));
    }
}

static void remember_rest(void)
{
    memcpy(rest, headless_last_pixels(), sizeof rest);
    seen_count = 0;
}

static void down(uint8_t key, uint32_t delay)
{
    headless_push(HOST_EVENT_KEY_DOWN, key, delay);
}

static void up(uint8_t key, uint32_t delay)
{
    headless_push(HOST_EVENT_KEY_UP, key, delay);
}

static bool all_classic(void)
{
    for (int i = 0; i < seen_count; i++) {
        if (!pictures[i].classic) {
            return false;
        }
    }

    return true;
}

/* How long after a key that goes down in the middle of a wait something moves. */
static uint32_t response(unsigned fps, uint32_t delay)
{
    start();
    set_rate(fps, 0);
    play(SETTLED);
    remember_rest();
    uint32_t pressed = host_time_ms() + delay;
    down(SC_RIGHT, delay);
    play(3);

    for (int i = 0; i < seen_count; i++) {
        if (pictures[i].moved) {
            CHECK(pictures[i].time >= pressed && !pictures[i].classic);
            return pictures[i].time - pressed;
        }
    }

    return UINT32_MAX;
}

static void test_a_key_shows_at_once(void)
{
    CHECK(response(30, 40) <= 50);
    CHECK(response(60, 40) <= 34);
}

static void test_original_has_no_pictures_between(void)
{
    start();
    g.original = true;
    play(SETTLED);
    remember_rest();
    down(SC_RIGHT, 40);
    play(6);
    CHECK(seen_count > 0 && pictures[seen_count - 1].moved && all_classic() && !g.motion.active);

    start();
    g.smooth = false;
    play(2);
    down(SC_RIGHT, 40);
    play(6);
    CHECK(all_classic() && !g.motion.active);
}

static void test_speed(void)
{
    static const unsigned refresh[] = {0, 60, 75, 144};

    for (int i = 0; i < 8; i++) {
        start();
        g.smooth = i % 2 == 0;
        set_rate(30, refresh[i / 2]);
        play(1); /* from here on whole updates */
        uint32_t begin = host_time_ms();
        play(182);
        uint32_t took = host_time_ms() - begin;
        CHECK(took >= 19800 && took <= 20200);

        begin = host_time_ms();
        for (int pass = 0; pass < 100; pass++) {
            wait_show_pass(&g);
        }
        took = host_time_ms() - begin;
        CHECK(took >= 5225 && took <= 5775);

        headless_advance(1000);
        begin = host_time_ms();
        wait_fade_out(&g, 1, 236);
        took = host_time_ms() - begin;
        CHECK(took >= 1040 && took <= 1200);
    }
}

static void tap_jump(bool original, uint32_t delay)
{
    start();
    g.original = original;
    play(SETTLED);
    down(SC_Z, delay);
    up(SC_Z, delay + 20);
    play(2);
    CHECK((g.player.y < FLOOR_Y) == !original);
    CHECK(!g.keys.down[SC_Z]);
}

static void test_short_tap(void)
{
    for (uint32_t delay = 0; delay <= 80; delay += 20) {
        tap_jump(false, delay);
        tap_jump(true, delay);
    }
}

static void tap_and_switch(uint8_t key, uint32_t delay)
{
    start();
    play(SETTLED);
    down(SC_Z, 20);
    up(SC_Z, 40);
    down(key, delay);
    up(key, delay + 5);
    play(2);
    CHECK(!g.keys.down[SC_Z]);

    if (key == SC_F6) {
        CHECK(g.player.y < FLOOR_Y);
    }
}

static void test_a_tap_survives_f6(void)
{
    static const uint8_t keys[] = {SC_F6, SC_F7, SC_F8, SC_F9};

    for (int i = 0; i < 4; i++) {
        tap_and_switch(keys[i], 30);
        tap_and_switch(keys[i], 50);
    }
}

/* The slide ends with the update, also when it starts in the middle of the wait. */
static void test_switching_on_late(void)
{
    start();
    g.smooth = false;
    down(SC_RIGHT, 0);
    play(SETTLED);
    uint32_t due = g.update_ms + 110;
    slide_end_ms = 0;
    down(SC_F8, 40);
    play(1);
    CHECK(slide_end_ms == due);
}

static void test_no_item_slides_too_far(void)
{
    enum {
        HANG = 2,
        HANG_ROW = 2
    };

    start();
    set_map(120, 30, FLOOR_ROW, 3);
    g.tile_attributes[HANG].half[0] = g.tile_attributes[HANG].half[1] = (uint8_t)(TER_HANG | 3);

    for (int column = 0; column < 120; column++) {
        g.map.cells[column * 30 + HANG_ROW] = HANG;
    }

    bool air_turn = false;
    bool hung = false;

    for (int i = 0; i < 10; i++) { /* there and back: each round 30 updates */
        uint8_t ahead = i % 2 == 0 ? SC_RIGHT : SC_LEFT;
        uint8_t back = i % 2 == 0 ? SC_LEFT : SC_RIGHT;

        down(ahead, 35);
        play(8);
        down(SC_Z, 20);
        up(SC_Z, 60);
        play(3);
        up(ahead, 15);
        down(back, 45); /* in the air */
        play(2);
        air_turn |= g.player.state == (i % 2 == 0 ? PS_AIR_LEFT : PS_AIR_RIGHT);
        up(back, 70);
        play(4);
        down(SC_X, 30);
        down(SC_Z, 40);
        up(SC_Z, 90);
        play(8);
        hung |= g.player.state == PS_HANG;
        up(SC_X, 50);
        play(5);
    }

    CHECK(air_turn && hung && !too_far);
}

static void test_pause(void)
{
    start();
    down(SC_RIGHT, 0);
    play(SETTLED);
    int x = g.player.x;
    remember_rest();
    down(SC_F1, 50);
    down(SC_S, 1000);
    uint32_t begin = host_time_ms();
    play(1);
    CHECK(host_time_ms() - begin >= 1000 && g.player.x == x + 8);

    for (int i = 0; i < seen_count; i++) {
        CHECK(pictures[i].time - begin < 200 || pictures[i].classic);
    }

    seen_count = 0;
    play(3);
    CHECK(!all_classic() && g.player.x == x + 4 * 8);
}

static bool sign_says(const char *text)
{
    return strcmp(g.notice.text, text) == 0 && notice_is_shown(&g.notice, host_time_ms());
}

/* No mode key came through to the game. */
static void check_keys(void)
{
    while (keys_pending(&g.keys)) {
        uint8_t key = keys_take(&g.keys);
        CHECK(key != SC_F6 && key != SC_F7 && key != SC_F8 && key != SC_F9);
    }

    CHECK(g.keys.down[SC_RIGHT] && !g.keys.down[SC_F6] && !g.keys.down[SC_F7] && !g.keys.down[SC_F8] &&
          !g.keys.down[SC_F9]);
}

typedef enum moment {
    IN_SLIDE,
    IN_FADE,
    IN_HINT,
    IN_PAUSE,
    MOMENTS
} moment_t;

static void wait_in(moment_t moment)
{
    switch (moment) {
    case IN_SLIDE:
        play(2);
        break;
    case IN_FADE:
        wait_fade_out(&g, 1, 236);
        break;
    case IN_HINT:
        for (uint32_t i = 1; i <= 6; i++) {
            down(SC_ENTER, 700 * i);
        }
        hint_show(&g, 1110, 110, 2);
        break;
    default:
        down(SC_S, 400);
        (void)wait_key(&g);
        break;
    }
}

static void switch_in(moment_t moment, uint8_t key, const char *sign, bool original, bool smooth)
{
    /* the hint's keys come later than this one's */
    seen_count = 0;
    down(key, 30);
    up(key, 45);
    uint32_t pressed = host_time_ms() + 45;
    wait_in(moment);

    CHECK(strcmp(g.notice.text, sign) == 0 && g.original == original && g.smooth == smooth);
    check_keys();

    for (int i = 0; i < seen_count; i++) { /* the last picture stays until the next update */
        const seen_t *p = &pictures[i];
        CHECK(p->time < pressed || p->classic || p->still || motion_is_smooth(&g));
    }

    while (seen_count > 0 && moment == IN_HINT && keys_pending(&g.keys)) {
        (void)keys_take(&g.keys);
    }
}

static void test_switching(void)
{
    for (int moment = IN_SLIDE; moment < MOMENTS; moment++) {
        start();
        down(SC_RIGHT, 0);
        play(3);
        switch_in((moment_t)moment, SC_F9, "ORIGINAL", true, true);
        headless_advance(5000); /* the hint's other keys */
        wait_frame(&g);
        switch_in((moment_t)moment, SC_F8, "ORIGINAL", true, true);
        headless_advance(5000);
        wait_frame(&g);
        switch_in((moment_t)moment, SC_F7, "SPEAKER", true, true); /* the sound is not an improvement */
        CHECK(g.sound.mode == SOUND_SPEAKER);
        headless_advance(5000);
        wait_frame(&g);
        switch_in((moment_t)moment, SC_F9, "IMPROVED", false, true);
        headless_advance(5000);
        wait_frame(&g);
        switch_in((moment_t)moment, SC_F7, "ADLIB", false, true);
        CHECK(g.sound.mode == SOUND_ADLIB);
        headless_advance(5000);
        wait_frame(&g);
        switch_in((moment_t)moment, SC_F8, "SMOOTH OFF", false, false);
        headless_advance(5000);
        wait_frame(&g);
        switch_in((moment_t)moment, SC_F8, "SMOOTH ON", false, true);
        headless_advance(5000);
        wait_frame(&g);
        CHECK(!bad_panel);
    }

    start();
    play(1);
    down(SC_F6, 30);
    play(1);
    CHECK(sign_says("60 FPS") && g.motion.pacer.fps == 60);
    down(SC_F6, 30);
    play(1);
    CHECK(sign_says("30 FPS") && g.motion.pacer.fps == 30);
}

/* The credits follow the song that plays: the sign answers at once, the switch comes after the intro. */
static void test_the_intro_keeps_its_card(void)
{
    start();
    g.in_intro = true;
    play(1);
    down(SC_F7, 30);
    play(1);
    CHECK(sign_says("SPEAKER") && g.sound.mode == SOUND_ADLIB && g.switch_after_intro);
    down(SC_F7, 30);
    play(1);
    CHECK(sign_says("ADLIB") && g.sound.mode == SOUND_ADLIB && !g.switch_after_intro);
}

static void test_panel(void)
{
    start();
    memset(g.renderer.pages[0] + PLAYFIELD_PIXELS, 77, SCREEN_W);
    memset(g.renderer.pages[1] + PLAYFIELD_PIXELS, 77, SCREEN_W);
    down(SC_RIGHT, 0);
    play(20);
    CHECK(!bad_panel && !all_classic());
}

static int pictures_left;

static void stop_later(void)
{
    note_picture();

    if (--pictures_left == 0) {
        g.result = RES_LIFE_LOST;
    }
}

static void test_no_streak(void)
{
    start();
    play(3);
    pictures_left = 200;
    headless_on_present(stop_later);
    g.player.x = 200; /* a level that starts elsewhere */
    level_play(&g);
    CHECK(pictures_left <= 0 && !streak);

    start();
    set_map(120, 30, FLOOR_ROW, 3);
    g.freeze = true; /* the view stays where the hint must move it */
    g.scr_x = 130;
    g.scr_y = 36;
    play(2);
    widest_view_step = 0;
    down(SC_ENTER, 900);
    down(SC_ENTER, 1800);
    down(SC_ENTER, 2700);
    hint_show(&g, 1110, 110, 2);
    CHECK(g.scr_y == 30 && !streak);

    start();
    set_map(292, 34, FLOOR_ROW, 3);
    play(3);
    widest_view_step = 16;
    seen_count = 0;
    flight_to_level5(&g);
    CHECK(g.scr_x > 300 && !streak && !all_classic());
}

int main(void)
{
    host_set_picture_size(SCREEN_W, SCREEN_H);
    test_a_key_shows_at_once();
    test_original_has_no_pictures_between();
    test_speed();
    test_short_tap();
    test_a_tap_survives_f6();
    test_switching_on_late();
    test_no_item_slides_too_far();
    test_pause();
    test_switching();
    test_the_intro_keeps_its_card();
    test_panel();
    test_no_streak();
    return check_result();
}
