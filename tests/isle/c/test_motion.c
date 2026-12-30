/* What is presented while an island waits for its next turn, and when. */
#include "isle/game/motion.h"

#include <stdlib.h>

#include "isle/game/modes.h"
#include "isle/game/pointer.h"
#include "isle/game/window.h"
#include "tests/isle/c/small_island.h"

enum {
    MOST = 8000,
    WALKER = 3,
    VIEW_PIXELS = SCREEN_W * VIEW_H,
    BAR_PIXELS = SCREEN_W * (SCREEN_H - VIEW_H)
};

typedef struct seen {
    uint32_t time;
    bool page; /* it is the shown page itself */
    bool from_view;
    int walker_x, dragon_x, pointer_x;
} seen_t;

static const unsigned displays[] = {0, 50, 60, 75, 144};
static seen_t pictures[MOST];
static int seen_count;
static bool bad_bar;
static uint8_t last_picture[SCREEN_W * SCREEN_H];

static void note_picture(void)
{
    const uint8_t *pixels = headless_last_pixels(), *page = render_shown_pixels(&g.renderer);
    const view_t *view = motion_shown(&g);
    seen_t *p = &pictures[seen_count < MOST - 1 ? seen_count++ : seen_count];

    p->time = host_time_ms();
    p->page = memcmp(pixels, page, sizeof last_picture) == 0;
    p->from_view = view != NULL;
    p->walker_x = view != NULL ? view->objects[WALKER].x : 0;
    p->dragon_x = motion_dragon(&g).x;
    p->pointer_x = pointer_shown(&g, motion_dragon(&g)).x;
    bad_bar = bad_bar || memcmp(pixels + VIEW_PIXELS, page + VIEW_PIXELS, BAR_PIXELS) != 0;
    memcpy(last_picture, pixels, sizeof last_picture);
}

static void start(bool original, bool smooth, unsigned fps, unsigned display)
{
    headless_on_present(NULL);
    small_island_start();
    g.modes.original = original;
    g.modes.smooth = smooth;
    g.modes.fps = fps;
    headless_set_refresh_rate(display);
    motion_set_frame_rate(&g, fps);
    seen_count = 0;
    bad_bar = false;
    headless_on_present(note_picture);
}

static void settle(void)
{
    for (int i = 0; i < 3; i++) {
        small_island_turn();
    }

    seen_count = 0;
}

static unsigned longest_pause(void)
{
    unsigned longest = 0;

    for (int i = 1; i < seen_count; i++) {
        unsigned pause = pictures[i].time - pictures[i - 1].time;

        longest = pause > longest ? pause : longest;
    }

    return longest;
}

/* How long after the hand moves the pointer is seen to have moved. */
static unsigned response(bool smooth, unsigned fps, unsigned display)
{
    start(false, smooth, fps, display);
    settle();
    uint32_t moved = host_time_ms() + 30;
    int from = pointer_shown(&g, motion_dragon(&g)).x;

    headless_push_motion(40, 0, 30);
    small_island_turn();

    for (int i = 0; i < seen_count; i++) {
        if (pictures[i].time >= moved && pictures[i].pointer_x != from) {
            return pictures[i].time - moved;
        }
    }

    return 1000;
}

static void test_pointer_at_once(void)
{
    for (size_t i = 0; i < sizeof displays / sizeof displays[0]; i++) {
        unsigned limit = displays[i] == 0 ? 34 : 1500 / displays[i] + 5;

        CHECK(response(true, 30, displays[i]) <= limit);
        CHECK(response(false, 30, displays[i]) <= limit);
        CHECK(response(true, 60, displays[i]) <= limit);
    }
}

/* Nothing goes back, and nothing makes a leap. Returns in how many places the dragon was. */
static int count_places(void)
{
    int places = 1;

    for (int i = 1; i < seen_count; i++) {
        const seen_t *before = &pictures[i - 1], *now = &pictures[i];

        CHECK(now->from_view);
        CHECK(now->walker_x >= before->walker_x && now->walker_x - before->walker_x <= 1);
        CHECK(now->dragon_x >= before->dragon_x && now->dragon_x - before->dragon_x <= 4);
        places += now->dragon_x != before->dragon_x ? 1 : 0;
    }

    return places;
}

static void test_slides(void)
{
    enum {
        TURNS = 8
    };

    for (size_t i = 0; i < sizeof displays / sizeof displays[0]; i++) {
        for (unsigned fps = 30; fps <= 60; fps += 30) {
            start(false, true, fps, displays[i]);
            object_t *o = small_island_walker(180, 250, 600);

            headless_push_motion(400, 0, 0);
            settle();
            int from = o->x, dragon_from = g.dragons[0].x;

            for (int turn = 0; turn < TURNS; turn++) {
                headless_push_motion(100, 0, 0);
                small_island_turn();
            }

            CHECK(o->x - from == TURNS * 2 && g.dragons[0].x - dragon_from == TURNS * 8);
            CHECK(count_places() >= TURNS * (fps == 60 ? 5 : 3));
            CHECK(longest_pause() <= 45);
            CHECK(!bad_bar);
        }
    }
}

static int looks;

static void count_look(void)
{
    looks += motion_shown(&g) != NULL ? 1 : 0;
    note_picture();
}

static void test_original(void)
{
    for (size_t i = 0; i < sizeof displays / sizeof displays[0]; i++) {
        start(true, true, 30, displays[i]);
        small_island_walker(180, 250, 600);
        looks = 0;
        headless_on_present(count_look);

        for (int turn = 0; turn < 20; turn++) {
            small_island_turn();
        }

        CHECK(looks == 0);

        for (int k = 0; k < seen_count; k++) {
            CHECK(pictures[k].page);
        }
    }
}

static uint32_t time_of(int turns)
{
    small_island_turn();
    uint32_t before = host_time_ms();

    for (int i = 0; i < turns; i++) {
        small_island_turn();
    }

    return host_time_ms() - before;
}

static uint32_t time_of_a_page(void)
{
    uint32_t before = host_time_ms();

    g.random_seed = 1;
    window_reveal_page(&g);
    return host_time_ms() - before;
}

static void test_speed(void)
{
    start(true, false, 30, 0);
    uint32_t page = time_of_a_page();

    for (size_t i = 0; i < sizeof displays / sizeof displays[0]; i++) {
        for (int kind = 0; kind < 4; kind++) { /* original, still, 30, 60 */
            start(kind == 0, kind >= 2, kind == 3 ? 60 : 30, displays[i]);
            uint32_t took = time_of(182);

            CHECK(took > 19800 && took < 20200);
            g.game_speed = 0;
            took = time_of(182);
            CHECK(took > 9900 && took < 10100);
            took = time_of_a_page();
            CHECK(took * 100 >= page * 95 && took * 100 <= page * (displays[i] == 50 ? 130 : 107));
        }
    }
}

static void test_switching(void)
{
    static const uint8_t keys[] = {SC_F8, SC_F9, SC_F8, SC_F9, SC_F9, SC_F8, SC_F6};

    for (size_t i = 0; i < sizeof displays / sizeof displays[0]; i++) {
        start(false, true, 30, displays[i]);
        small_island_walker(180, 250, 600);
        settle();
        headless_push(HOST_EVENT_KEY_DOWN, SC_LSHIFT, 0);
        headless_push_button(HOST_EVENT_BUTTON_DOWN, HOST_BUTTON_RIGHT, 0);
        g.dragons[0].state = DRAGON_WON; /* the button does nothing */
        g.dragons[1].state = DRAGON_BEATEN;
        g.dragons[1].height = 10000;

        for (size_t k = 0; k < sizeof keys; k++) {
            headless_push(HOST_EVENT_KEY_DOWN, keys[k], 40);
            headless_push(HOST_EVENT_KEY_UP, keys[k], 45);
            small_island_turn();
            CHECK(g.keys.down[SC_LSHIFT] && g.mouse.down[MOUSE_RIGHT]);
            CHECK((motion_shown(&g) != NULL) == modes_is_improved(&g));
            CHECK(!bad_bar);
        }

        headless_push(HOST_EVENT_KEY_UP, SC_LSHIFT, 0);
        headless_push_button(HOST_EVENT_BUTTON_UP, HOST_BUTTON_RIGHT, 0);
        small_island_turn();
        CHECK(!g.keys.down[SC_LSHIFT] && !g.mouse.down[MOUSE_RIGHT]);
    }
}

/* ---- a window over a slide ---- */

static uint8_t before_window[SCREEN_W * SCREEN_H];
static bool window_seen, island_jumped, old_picture;

/* Left of the window and of its rolls nothing may move. */
static uint8_t before_switch[VIEW_PIXELS];

static void keep_improved_picture(void)
{
    note_picture();

    if (!g.modes.original) {
        memcpy(before_switch, last_picture, sizeof before_switch);
    }
}

/* The key comes in the middle of a slide, with everything on its way to the right. */
static void press_in_a_slide(uint8_t key, int turns)
{
    start(false, true, 60, 0);
    g.modes.fixes = true;
    headless_push_motion(400, 0, 0);
    settle();
    headless_on_present(keep_improved_picture);
    headless_push(HOST_EVENT_KEY_DOWN, key, 50);

    for (int i = 0; i < turns; i++) {
        headless_push_motion(100, 0, 0);
        small_island_turn();
    }
}

static void test_switching_in_a_slide(void)
{
    static const uint8_t keys[] = {SC_F8, SC_F5};

    for (size_t i = 0; i < sizeof keys; i++) {
        press_in_a_slide(keys[i], 3);

        for (int j = 1; j < seen_count; j++) {
            int step = pictures[j].dragon_x - pictures[j - 1].dragon_x;

            CHECK(step >= 0 && step <= 12); /* without smooth motion a turn's 8, and what was left of the slide */
            CHECK(pictures[j].pointer_x >= pictures[j - 1].pointer_x);
        }
    }

    /* The original goes on from the last picture of the improved game. */
    press_in_a_slide(SC_F9, 1);
    CHECK(g.modes.original);
    CHECK(memcmp(render_shown_pixels(&g.renderer), before_switch, sizeof before_switch) == 0);

    /* The right Shift key halts the turn that was on its way: everything slides back, without a leap. */
    press_in_a_slide(SC_RSHIFT, 3);

    for (int j = 1; j < seen_count; j++) {
        CHECK(abs(pictures[j].dragon_x - pictures[j - 1].dragon_x) <= 4);
    }

    CHECK(pictures[seen_count - 1].dragon_x == g.dragons[0].x);
}

static void watch_window(void)
{
    bool view = motion_shown(&g) != NULL;

    if (!view) {
        for (int y = 0; !window_seen && y < VIEW_H; y++) {
            island_jumped = island_jumped || memcmp(headless_last_pixels() + (ptrdiff_t)y * SCREEN_W,
                                                    before_window + (ptrdiff_t)y * SCREEN_W, 36) != 0;
        }

        window_seen = true;
        return;
    }

    if (window_seen) { /* after it: the walker must not be further back than it was */
        old_picture = old_picture || motion_shown(&g)->objects[WALKER].x < pictures[0].walker_x;
        return;
    }

    pictures[0].walker_x = motion_shown(&g)->objects[WALKER].x;
    memcpy(before_window, headless_last_pixels(), sizeof before_window);
}

static void test_window(void)
{
    for (size_t i = 0; i < sizeof displays / sizeof displays[0]; i++) {
        start(false, true, 30, displays[i]);

        for (int cell = 0; cell < g.map.width * g.map.height; cell++) {
            g.map.cells[cell] = (uint8_t)(cell % 13); /* so that a moved ground is seen */
        }

        for (int k = 0; k < 13; k++) {
            small_assets.tiles.infos[k].terrain = 3;
        }

        object_t *o = small_island_walker(84, 250, 600);

        o->owner = OWNER_PLAYER;
        settle();
        window_seen = island_jumped = old_picture = false;
        headless_on_present(watch_window);
        headless_push_motion(200, 0, 10); /* the dragon flies, and the view follows */

        for (int turn = 0; turn < 14; turn++) {
            small_island_turn();
        }

        small_island_walker(g.pointer_x, g.pointer_y, g.pointer_x)->order = ORDER_NONE;
        headless_push_button(HOST_EVENT_BUTTON_DOWN, HOST_BUTTON_LEFT, 60);
        headless_push_button(HOST_EVENT_BUTTON_UP, HOST_BUTTON_LEFT, 65);
        small_island_turn();
        headless_push(HOST_EVENT_KEY_DOWN, SC_ESC, 2000);
        headless_push(HOST_EVENT_KEY_UP, SC_ESC, 2010);
        small_island_turn();
        small_island_turn();
        CHECK(window_seen && !island_jumped && !old_picture);
    }
}

int main(void)
{
    test_pointer_at_once();
    test_slides();
    test_original();
    test_speed();
    test_switching();
    test_switching_in_a_slide();
    test_window();
    return check_result();
}
