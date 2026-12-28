/* The keys that the window takes for itself: src/host/sdl/window_keys.c. */
#include "host/sdl/window_keys.h"
#include "tests/common/check.h"

enum {
    ALT = 56,
    ENTER = 28,
    A = 30
};

static window_keys_t keys;
static host_event_t events[2];
static int count;

static void start(void)
{
    memset(&keys, 0, sizeof keys);
}

static window_action_t press(SDL_Scancode code, bool alt_is_down)
{
    return window_keys_take(&keys, code, true, alt_is_down, events, &count);
}

static window_action_t release(SDL_Scancode code)
{
    return window_keys_take(&keys, code, false, false, events, &count);
}

static bool told(int i, host_event_type_t type, uint8_t scan_code)
{
    return i < count && events[i].type == type && events[i].scan_code == scan_code;
}

static bool told_only(host_event_type_t type, uint8_t scan_code)
{
    return count == 1 && told(0, type, scan_code);
}

static void test_other_keys(void)
{
    start();
    CHECK(press(SDL_SCANCODE_A, false) == WINDOW_NOTHING && told_only(HOST_EVENT_KEY_DOWN, A));
    CHECK(release(SDL_SCANCODE_A) == WINDOW_NOTHING && told_only(HOST_EVENT_KEY_UP, A));
    CHECK(press(SDL_SCANCODE_RETURN, false) == WINDOW_NOTHING && told_only(HOST_EVENT_KEY_DOWN, ENTER));
    CHECK(release(SDL_SCANCODE_RETURN) == WINDOW_NOTHING && told_only(HOST_EVENT_KEY_UP, ENTER));
    CHECK(press(SDL_SCANCODE_LGUI, false) == WINDOW_NOTHING && count == 0); /* the PC had no such key */
}

static void test_function_keys(void)
{
    start();
    CHECK(press(SDL_SCANCODE_F11, false) == WINDOW_FULL_SCREEN && count == 0);
    CHECK(release(SDL_SCANCODE_F11) == WINDOW_NOTHING && count == 0);
    CHECK(press(SDL_SCANCODE_F12, false) == WINDOW_NEXT_SIZE && count == 0);
    CHECK(release(SDL_SCANCODE_F12) == WINDOW_NOTHING && count == 0);
}

static void test_alt_for_the_game(void)
{
    start();
    CHECK(press(SDL_SCANCODE_LALT, true) == WINDOW_NOTHING && count == 0);
    CHECK(release(SDL_SCANCODE_LALT) == WINDOW_NOTHING && count == 2);
    CHECK(told(0, HOST_EVENT_KEY_DOWN, ALT) && told(1, HOST_EVENT_KEY_UP, ALT));

    press(SDL_SCANCODE_LALT, true);
    CHECK(press(SDL_SCANCODE_A, true) == WINDOW_NOTHING && count == 2);
    CHECK(told(0, HOST_EVENT_KEY_DOWN, ALT) && told(1, HOST_EVENT_KEY_DOWN, A));
    release(SDL_SCANCODE_A);
    CHECK(told_only(HOST_EVENT_KEY_UP, A));
    release(SDL_SCANCODE_LALT);
    CHECK(told_only(HOST_EVENT_KEY_UP, ALT));
}

static void check_alt_enter(SDL_Scancode alt, SDL_Scancode enter, bool enter_goes_up_first)
{
    start();
    press(alt, true);
    CHECK(count == 0);
    CHECK(press(enter, true) == WINDOW_FULL_SCREEN && count == 0);
    CHECK(release(enter_goes_up_first ? enter : alt) == WINDOW_NOTHING && count == 0);
    CHECK(release(enter_goes_up_first ? alt : enter) == WINDOW_NOTHING && count == 0);

    /* and then both are the game's again */
    press(enter, false);
    CHECK(told_only(HOST_EVENT_KEY_DOWN, ENTER));
    release(enter);
    CHECK(told_only(HOST_EVENT_KEY_UP, ENTER));
    press(alt, true);
    release(alt);
    CHECK(count == 2);
}

static void test_alt_enter(void)
{
    static const SDL_Scancode alts[] = {SDL_SCANCODE_LALT, SDL_SCANCODE_RALT};
    static const SDL_Scancode enters[] = {SDL_SCANCODE_RETURN, SDL_SCANCODE_KP_ENTER};

    for (int i = 0; i < 4; i++) {
        check_alt_enter(alts[i / 2], enters[i % 2], true);
        check_alt_enter(alts[i / 2], enters[i % 2], false);
    }
}

static void test_alt_enter_twice(void)
{
    start();
    press(SDL_SCANCODE_LALT, true);

    for (int i = 0; i < 2; i++) {
        CHECK(press(SDL_SCANCODE_RETURN, true) == WINDOW_FULL_SCREEN && count == 0);
        CHECK(release(SDL_SCANCODE_RETURN) == WINDOW_NOTHING && count == 0);
    }

    CHECK(release(SDL_SCANCODE_LALT) == WINDOW_NOTHING && count == 0);
}

/* The game knows that Alt is down, so it must hear that it goes up. */
static void test_alt_enter_after_another_key(void)
{
    start();
    press(SDL_SCANCODE_LALT, true);
    press(SDL_SCANCODE_A, true);
    release(SDL_SCANCODE_A);
    CHECK(press(SDL_SCANCODE_RETURN, true) == WINDOW_FULL_SCREEN && count == 0);
    release(SDL_SCANCODE_RETURN);
    CHECK(count == 0);
    release(SDL_SCANCODE_LALT);
    CHECK(told_only(HOST_EVENT_KEY_UP, ALT));
}

int main(void)
{
    test_other_keys();
    test_function_keys();
    test_alt_for_the_game();
    test_alt_enter();
    test_alt_enter_twice();
    test_alt_enter_after_another_key();
    return check_result();
}
