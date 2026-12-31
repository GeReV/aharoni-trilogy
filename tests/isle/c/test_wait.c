/* The waits, headless. Run without arguments; the tests run this program again, as "test_wait turn" and so on. */
#include "isle/game/wait.h"

#include <stdlib.h>

#include "isle/game/choice.h"
#include "isle/game/modes.h"
#include "isle/game/text_input.h"
#include "isle/game/window.h"
#include "tests/isle/c/small_game.h"

enum {
    KEY_ON = 0x20 /* in the AdLib's registers B0h to B8h */
};

static uint32_t turns_take(int turns)
{
    uint32_t before;

    wait_turn(&g);
    before = host_time_ms();

    for (int i = 0; i < turns; i++) {
        wait_turn(&g);
    }

    return host_time_ms() - before;
}

static void the_pace(void)
{
    uint32_t took;

    small_game_start(true);
    took = turns_take(91);
    CHECK(took > 9880 && took < 10120);
    g.game_speed = 0;
    took = turns_take(91);
    CHECK(took > 4940 && took < 5060);
    CHECK(headless_last_pixels() != NULL);

    g.game_speed = 1;
    headless_advance(60000);
    wait_turn(&g);
    uint32_t first = host_time_ms();
    wait_turn(&g);
    uint32_t second = host_time_ms();
    wait_turn(&g);
    CHECK(second - first >= 54 && host_time_ms() - second >= 54);
}

static int presses_in(unsigned ms)
{
    int count = 0;

    wait_ms(&g, ms);

    while (keys_waiting(&g.keys)) {
        keys_read(&g.keys);
        count++;
    }

    return count;
}

static void a_held_key_repeats(void)
{
    small_game_start(false);
    g.key_repeat = true;
    headless_push(HOST_EVENT_KEY_DOWN, SC_W, 0);
    CHECK(presses_in(495) == 1);
    CHECK(presses_in(50) == 1);
    CHECK(presses_in(910) == 10);
    headless_push(HOST_EVENT_KEY_UP, SC_W, 0);
    CHECK(presses_in(2000) == 0 && !g.keys.down[SC_W]);
    g.key_repeat = false;
    headless_push(HOST_EVENT_KEY_DOWN, SC_W, 0);
    CHECK(presses_in(2000) == 1);
}

static void some_keys_never_reach_the_game(void)
{
    static const uint8_t codes[] = {63, 64, 65, 66, 67, 101, 200, 255};
    keys_t before;

    small_game_start(false);
    g.key_repeat = true;
    before = g.keys;

    for (size_t i = 0; i < sizeof codes; i++) {
        headless_push(HOST_EVENT_KEY_DOWN, codes[i], 0);
    }

    wait_ms(&g, 1000);
    CHECK(memcmp(&before, &g.keys, sizeof before) == 0);
}

/* Presses a key during a wait. Returns the sign that is shown then. */
static const char *sign_of(uint8_t key)
{
    g.notice.text[0] = '\0';
    headless_push(HOST_EVENT_KEY_DOWN, key, 0);
    headless_push(HOST_EVENT_KEY_UP, key, 0);
    wait_ms(&g, 20);
    return g.notice.text;
}

static void keys_change_the_modes(void)
{
    small_game_start(false);
    modes_t improved = {false, true, true, 30};
    keys_t before = g.keys;

    g.modes = improved;
    CHECK(modes_is_improved(&g) && modes_is_smooth(&g) && modes_has_repairs(&g));
    CHECK(strcmp(sign_of(SC_F8), "SMOOTH OFF") == 0 && !modes_is_smooth(&g) && modes_has_repairs(&g));
    CHECK(strcmp(sign_of(SC_F6), "60 FPS") == 0 && g.modes.fps == 60);
    CHECK(strcmp(sign_of(SC_F5), "FIXES OFF") == 0 && !modes_has_repairs(&g));
    CHECK(strcmp(sign_of(SC_F7), "SPEAKER") == 0);
    CHECK(strcmp(sign_of(SC_F7), "ADLIB") == 0);

    modes_t changed = g.modes;

    CHECK(strcmp(sign_of(SC_F9), "ORIGINAL") == 0 && !modes_is_improved(&g));
    CHECK(strcmp(sign_of(SC_F5), "ORIGINAL") == 0 && strcmp(sign_of(SC_F6), "ORIGINAL") == 0);
    CHECK(strcmp(sign_of(SC_F8), "ORIGINAL") == 0);
    CHECK(strcmp(sign_of(SC_F9), "IMPROVED") == 0 && modes_is_improved(&g));
    CHECK(g.modes.smooth == changed.smooth && g.modes.fixes == changed.fixes && g.modes.fps == changed.fps);

    CHECK(strcmp(sign_of(SC_F8), "SMOOTH ON") == 0 && strcmp(sign_of(SC_F5), "FIXES ON") == 0);
    CHECK(strcmp(sign_of(SC_F6), "30 FPS") == 0);
    CHECK(memcmp(&before, &g.keys, sizeof before) == 0);

    sign_of(SC_F9);
    CHECK(!modes_is_smooth(&g) && !modes_has_repairs(&g));
}

static host_mouse_mode_t seen_mode;

static void see_mode(void)
{
    seen_mode = headless_mouse_mode();
}

static void the_mouse_has_the_mode_of_the_wait(void)
{
    small_game_start(true);
    headless_on_present(see_mode);
    wait_turn(&g);
    CHECK(seen_mode == HOST_MOUSE_MOTION);
    headless_push(HOST_EVENT_KEY_DOWN, SC_ESC, 100);
    choice_wait(&g, 1);
    CHECK(seen_mode == HOST_MOUSE_PLACE);
    g.mouse.key_control = true;
    wait_turn(&g);
    CHECK(seen_mode == HOST_MOUSE_OFF);
    headless_push(HOST_EVENT_KEY_DOWN, SC_ESC, 100);
    choice_wait(&g, 1);
    CHECK(seen_mode == HOST_MOUSE_OFF);
    headless_on_present(NULL);
}

static void motion_and_presses_in_a_turn(void)
{
    int16_t dx, dy;

    small_game_start(true);
    wait_turn(&g);
    headless_push_motion(30, 20, 10);
    headless_push_button(HOST_EVENT_BUTTON_DOWN, HOST_BUTTON_LEFT, 10);
    headless_push_button(HOST_EVENT_BUTTON_UP, HOST_BUTTON_LEFT, 0);
    headless_push_button(HOST_EVENT_BUTTON_DOWN, HOST_BUTTON_LEFT, 0);
    headless_push_button(HOST_EVENT_BUTTON_UP, HOST_BUTTON_LEFT, 0);
    wait_turn(&g);
    mouse_take_motion(&g.mouse, &dx, &dy);
    CHECK(dx == 30 && dy == 10);
    CHECK(mouse_pressed(&g.mouse, MOUSE_LEFT) && !mouse_pressed(&g.mouse, MOUSE_LEFT));
}

static void keys_and_clicks(void)
{
    uint32_t before;

    small_game_start(true);
    keys_press(&g.keys, SC_A);
    before = host_time_ms();
    CHECK(wait_key(&g) == SC_A && host_time_ms() == before);
    headless_push(HOST_EVENT_KEY_DOWN, SC_ENTER, 300);
    CHECK(wait_key(&g) == SC_ENTER && host_time_ms() - before >= 300 && host_time_ms() - before < 310);

    keys_press(&g.keys, SC_A); /* from before the wait: forgotten */
    before = host_time_ms();
    headless_push_button(HOST_EVENT_BUTTON_DOWN, HOST_BUTTON_LEFT, 200);
    wait_key_or_click(&g);
    CHECK(host_time_ms() - before >= 200 && host_time_ms() - before < 230 && !mouse_pressed(&g.mouse, MOUSE_LEFT));

    before = host_time_ms();
    wait_key_rounds(&g, 20);
    CHECK(host_time_ms() - before > 2000 && host_time_ms() - before < 2300);
    before = host_time_ms();
    headless_push(HOST_EVENT_KEY_DOWN, SC_ENTER, 300);
    wait_key_rounds(&g, 20);
    CHECK(host_time_ms() - before < 500 && !keys_waiting(&g.keys));
}

static int steps[4];

static void count_step(game_t *game, game_place_t place, void *context)
{
    CHECK(game == &g && context == steps);
    steps[place]++;

    if (place == PLACE_CHOICE) {
        keys_press(&g.keys, SC_S);
    }
}

static void hooks_take_the_place_of_time(void)
{
    uint32_t before;

    small_game_start(true);
    g.hooks.context = steps;
    g.hooks.step = count_step;
    before = host_time_ms();
    wait_speed(&g);
    wait_turn(&g);
    wait_two_ticks(&g);
    wait_tick(&g);
    wait_ms(&g, 200);
    CHECK(wait_key(&g) == SC_S);
    wait_key_or_click(&g);
    window_open(&g, 40, 40, 200, 140);
    window_unroll(&g);
    window_reveal_page(&g);
    CHECK(steps[PLACE_SPEED] == 2 && steps[PLACE_TWO_TICKS] == 1 && steps[PLACE_TICK] == 1 && steps[PLACE_CHOICE] == 2);
    CHECK(host_time_ms() == before);
}

/* ---- closing the window during a wait ---- */

static uint16_t last_keys[ADLIB_VOICES];

static void on_chip_write(host_chip_t chip, uint8_t reg, uint16_t value)
{
    if (chip == HOST_CHIP_OPL2 && reg >= 0xB0 && reg < 0xB0 + ADLIB_VOICES) {
        last_keys[reg - 0xB0] = value;
    }
}

/* A long note of the music, and an effect. */
static void play_something(void)
{
    static const uint8_t events[] = {0, 0, 0x00, 57, 128, 255, 255, 0x30, 0, 0};
    static songs_t songs;

    songs.count = 1;
    songs.tracks[0].events = events;
    songs.tracks[0].event_count = 2;
    headless_on_chip_write(on_chip_write);
    sound_start(&g.sound, &small_driver, &songs, DEVICE_ADLIB);
    sound_play_track(&g, 0, true, true);
    sound_play_effect(&g, EFFECT_BLOW, 100);
    headless_advance(20);

    if ((last_keys[0] & KEY_ON) == 0 || (last_keys[ADLIB_EFFECT_VOICE] & KEY_ON) == 0) {
        exit(6);
    }
}

static void check_silence(void)
{
    if (headless_has_sound_driver() || headless_sound_lock_depth() != 0) {
        _Exit(7);
    }

    for (int i = 0; i < ADLIB_VOICES; i++) {
        if ((last_keys[i] & KEY_ON) != 0) {
            _Exit(8);
        }
    }
}

/* Runs last of all at exit. */
static void check_shutdown(void)
{
    check_silence();

    if (headless_shutdown_count() != 1 || headless_mouse_mode() != HOST_MOUSE_OFF) {
        _Exit(3);
    }
}

static void wait_turns(void)
{
    for (int i = 0; i < 3; i++) {
        wait_turn(&g);
    }
}

static void wait_200_ms(void)
{
    wait_ms(&g, 200);
}

static void wait_choosing(void)
{
    choice_wait(&g, 1);
}

static void wait_unrolling(void)
{
    window_open(&g, 40, 40, 200, 168);
    window_unroll(&g);
}

static void wait_revealing(void)
{
    window_reveal_page(&g);
}

static void wait_typing(void)
{
    uint8_t name[NAME_SIZE] = {0};

    text_input(&g, 100, 100, 12, name);
}

static void wait_clicking(void)
{
    wait_key_or_click(&g);
}

static const struct {
    const char *name;
    void (*wait)(void);
} waits[] = {
    {"turn", wait_turns},       {"delay", wait_200_ms}, {"choice", wait_choosing}, {"unroll", wait_unrolling},
    {"reveal", wait_revealing}, {"input", wait_typing}, {"click", wait_clicking},
};

enum {
    WAIT_COUNT = sizeof waits / sizeof waits[0]
};

static int run_child(const char *name)
{
    atexit(check_shutdown);
    small_game_start(true);
    play_something();
    host_set_mouse_mode(HOST_MOUSE_MOTION);
    headless_push(HOST_EVENT_QUIT, 0, 40);

    for (int i = 0; i < WAIT_COUNT; i++) {
        if (strcmp(waits[i].name, name) == 0) {
            waits[i].wait();
        }
    }

    return 5; /* the wait came back */
}

static void quitting_in_every_wait(const char *program)
{
    for (int i = 0; i < WAIT_COUNT; i++) {
        char command[1000];

        snprintf(command, sizeof command, "\"%s\" %s", program, waits[i].name);
        int status = system(command); /* NOLINT(cert-env33-c): the test runs the game as a program of its own */
        CHECK(status == 0);
    }
}

/* A sign lies over what is shown for a while; the page itself stays as it is. */
static void a_sign_is_shown(void)
{
    static const uint8_t blank[SCREEN_W * SCREEN_H] = {0};

    small_game_start(false);
    wait_tick(&g);
    CHECK(memcmp(headless_last_pixels(), blank, sizeof blank) == 0);
    notice_set(&g.notice, "SCORES NOT SAVED", host_time_ms());
    wait_tick(&g);
    CHECK(memcmp(headless_last_pixels(), blank, sizeof blank) != 0);
    CHECK(memcmp(g.renderer.pages[0], blank, sizeof blank) == 0);
    headless_advance(NOTICE_MS);
    wait_tick(&g);
    CHECK(memcmp(headless_last_pixels(), blank, sizeof blank) == 0);
}

int main(int argc, char **argv)
{
    if (argc == 2) {
        return run_child(argv[1]);
    }

    a_sign_is_shown();

    the_pace();
    a_held_key_repeats();
    some_keys_never_reach_the_game();
    keys_change_the_modes();
    the_mouse_has_the_mode_of_the_wait();
    motion_and_presses_in_a_turn();
    keys_and_clicks();
    hooks_take_the_place_of_time();
    quitting_in_every_wait(argv[0]);
    return check_result();
}
