/* test_wait: the waits, headless. Run without arguments; the tests run this program again, as "test_wait quit-frame"
 * and so on. */
#include "skate/game/wait.h"

#include <stdlib.h>
#include <string.h>

#include "host/headless/host_headless.h"
#include "tests/common/check.h"

static game_t g;
static uint8_t speaker[SPEAKER_MUSIC_SIZE];
static songs_t songs = {NULL, speaker};

static void start(void)
{
    memset(&g, 0, sizeof g);
    keys_init(&g.keys);
    render_init(&g.renderer);
    colors_init(&g.colors);
    sound_init(&g.sound, &songs, SOUND_SPEAKER, NULL, NULL);
    g.sound.on = true;
    sound_start(&g.sound);
    headless_set_time_limit(host_time_ms() + 600000);
}

static void test_frame_pace(void)
{
    start();
    wait_frame(&g);
    uint32_t begin = host_time_ms();
    for (int i = 0; i < 91; i++) {
        wait_frame(&g);
    }
    uint32_t took = host_time_ms() - begin;
    CHECK(took > 9880 && took < 10120);
}

static void test_the_host_runs_the_sound(void)
{
    start();
    for (int i = 0; i < 4; i++) {
        speaker[i * 4 + 2] = 0x10; /* a tone, then 12 ticks to the next */
        speaker[i * 4 + 4] = 12;
    }
    sound_start_speaker_music(&g.sound, 0);
    wait_frame(&g);
    uint32_t ticks = g.sound.tick;
    headless_advance(60000);
    wait_frame(&g);
    CHECK(g.sound.tick == ticks); /* no driver was started */
    uint32_t first = host_time_ms();
    wait_frame(&g);
    uint32_t second = host_time_ms();
    wait_frame(&g);
    CHECK(second - first >= 54 && host_time_ms() - second >= 54);
}

static int driver_ticks;

static unsigned driver_rate(void *context)
{
    (void)context;
    return 96;
}

static void driver_tick(void *context)
{
    (void)context;
    driver_ticks++;
}

/* The host's part: the driver runs whenever time passes. */
static void test_driver_runs_with_the_time(void)
{
    static const host_sound_driver_t driver = {driver_rate, driver_tick, NULL};
    static const uint8_t pixels[SCREEN_W * SCREEN_H] = {0};
    static const uint8_t rgb[256][3] = {{0}};

    host_start_sound_driver(&driver);
    headless_set_present_time(50);

    for (int i = 0; i < 10; i++) {
        host_sleep_ms(20);
        headless_advance(30);
        host_present(pixels, rgb);
    }

    headless_set_present_time(0);
    CHECK(driver_ticks >= 95 && driver_ticks <= 97 && headless_has_sound_driver());
    host_stop_sound_driver();
    headless_advance(1000);
    CHECK(driver_ticks <= 97 && !headless_has_sound_driver());
}

static void test_pass_and_fade(void)
{
    start();
    uint32_t before = host_time_ms();
    wait_show_pass(&g);
    CHECK(host_time_ms() - before == PASS_MS);
    before = host_time_ms();
    wait_fade_out(&g, 1, 236);
    uint32_t took = host_time_ms() - before;
    CHECK(took > 1040 && took < 1090); /* 64 steps at 60 a second */
    CHECK(g.colors.shown[12][0] == 0 && g.colors.shown[0][0] == g.colors.saved[0][0]);
}

static int presses(unsigned ms)
{
    int count = 0;
    uint32_t until = host_time_ms() + ms;
    while ((int32_t)(until - host_time_ms()) > 0) {
        wait_show_pass(&g);
    }
    while (keys_pending(&g.keys)) {
        keys_take(&g.keys);
        count++;
    }
    return count;
}

static void test_key_repeat(void)
{
    start();
    g.key_repeat = true;
    headless_push(HOST_EVENT_KEY_DOWN, SC_SPACE, 0);
    CHECK(presses(495) == 1);
    CHECK(presses(55) == 1);
    CHECK(presses(910) == 10);
    headless_push(HOST_EVENT_KEY_DOWN, SC_LEFT, 0);
    CHECK(presses(495) == 1);
    CHECK(presses(110) >= 1 && g.keys.down[SC_SPACE]);
    headless_push(HOST_EVENT_KEY_UP, SC_SPACE, 0); /* not the repeating key */
    CHECK(presses(91) == 1);
    headless_push(HOST_EVENT_KEY_UP, SC_LEFT, 0);
    CHECK(presses(2000) == 0 && !g.keys.down[SC_LEFT]);

    start();
    headless_push(HOST_EVENT_KEY_DOWN, SC_SPACE, 0);
    CHECK(presses(3000) == 1); /* off */
}

/* Z and X are read beside Ins and number-pad 5 by the level itself (design 7.3), never put in their place: a key held
 * while a level ends comes up as itself, and nothing stays down. */
static void test_z_and_x_come_up(void)
{
    start();
    g.key_repeat = true;
    headless_push(HOST_EVENT_KEY_DOWN, SC_Z, 0);
    headless_push(HOST_EVENT_KEY_DOWN, SC_X, 0);
    wait_frame(&g);
    CHECK(g.keys.down[SC_Z] && g.keys.down[SC_X] && !g.keys.down[SC_INS] && !g.keys.down[SC_PAD5]);
    uint8_t first = keys_take(&g.keys);
    uint8_t second = keys_take(&g.keys);
    CHECK(first == SC_Z && second == SC_X);
    headless_push(HOST_EVENT_KEY_UP, SC_Z, 0);
    headless_push(HOST_EVENT_KEY_UP, SC_X, 0);
    for (int i = 0; i < 20; i++) {
        wait_frame(&g);
    }
    CHECK(!g.keys.down[SC_Z] && !g.keys.down[SC_X] && !g.keys.down[SC_INS] && !g.keys.down[SC_PAD5]);
}

static void test_wait_key(void)
{
    start();
    keys_press(&g.keys, SC_ESC);
    headless_push(HOST_EVENT_KEY_DOWN, SC_ENTER, 300);
    uint32_t before = host_time_ms();
    CHECK(wait_key(&g) == SC_ESC && host_time_ms() == before);
    CHECK(wait_key(&g) == SC_ENTER && host_time_ms() - before >= 300 && host_time_ms() - before < 310);
}

static int updates;

static void count_update(game_t *game, game_place_t place, void *context)
{
    CHECK(game == &g && context == &updates);
    updates += place == PLACE_PASS ? 100 : 1;
}

static uint8_t answer(game_t *game, void *context)
{
    (void)game;
    (void)context;
    return SC_S;
}

static void test_hooks(void)
{
    start();
    g.hooks.context = &updates;
    g.hooks.before_update = count_update;
    g.hooks.before_key_wait = answer;
    uint32_t before = host_time_ms();
    uint32_t ticks = g.sound.tick;
    wait_frame(&g);
    wait_show_pass(&g);
    wait_frames_or_key(&g, 3);
    CHECK(updates == 104);
    CHECK(wait_key(&g) == SC_S && !g.keys.down[SC_S]);
    wait_fade_in(&g, 1, 236);
    CHECK(g.sound.tick - ticks == 2 * 63 && host_time_ms() == before);
}

/* Runs last of all at exit, after host_shutdown. */
static void check_shutdown(void)
{
    if (headless_shutdown_count() != 1 || headless_has_sound_driver() || headless_sound_lock_depth() != 0) {
        _Exit(3);
    }
}

static int run_child(const char *what)
{
    static const host_sound_driver_t driver = {driver_rate, driver_tick, NULL};

    atexit(check_shutdown);
    start();
    host_start_sound_driver(&driver);
    headless_push(HOST_EVENT_QUIT, 0, 40);
    if (strcmp(what, "quit-frame") == 0) {
        for (int i = 0; i < 3; i++) {
            wait_frame(&g);
        }
    } else if (strcmp(what, "quit-pass") == 0) {
        for (int i = 0; i < 3; i++) {
            wait_show_pass(&g);
        }
    } else if (strcmp(what, "quit-key") == 0) {
        wait_key(&g);
    } else if (strcmp(what, "quit-fade") == 0) {
        wait_fade_in(&g, 1, 236);
    }
    return 5; /* the wait came back */
}

static void test_quit_in_every_wait(const char *program)
{
    static const char *const modes[] = {"quit-frame", "quit-pass", "quit-key", "quit-fade"};
    for (int i = 0; i < 4; i++) {
        char command[1000];
        snprintf(command, sizeof command, "\"%s\" %s", program, modes[i]);
        int status = system(command); /* NOLINT(cert-env33-c): the test runs the game as a program of its own */
        CHECK(status == 0);
    }
}

int main(int argc, char **argv)
{
    if (argc == 2) {
        return run_child(argv[1]);
    }
    test_frame_pace();
    test_the_host_runs_the_sound();
    test_driver_runs_with_the_time();
    test_pass_and_fade();
    test_key_repeat();
    test_z_and_x_come_up();
    test_wait_key();
    test_hooks();
    test_quit_in_every_wait(argv[0]);
    return check_result();
}
