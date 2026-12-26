/* test_driver: sound drivers on the DOS host. Run by tests/skate/tools/test_dos.py.
 *
 *   testdrv card | nocard   checks the ticks, the lock and the chips; is there an AdLib card?
 *   testdrv leave HOW       ends with a driver running: return, abort, error
 *
 * Prints a line for each check, "ok" or "FAILED" in front. */
#include <stdlib.h>

#include "tests/common/dos/checks.h"

const host_program_t host_program = {"testdrv", "Driver test"};

enum {
    FILE_BYTES = 200 * 1024,
    VGA_STATUS = 0x3DA,
    RETRACE = 8
};

static volatile unsigned rate, next_rate, tick_ms;
static volatile unsigned ticks;
static volatile bool in_tick, overlapped;

static volatile unsigned pictures; /* that the display has begun, as seen by whoever looks */
static volatile bool in_retrace;

static void watch_display(void)
{
    bool retrace = (inp(VGA_STATUS) & RETRACE) != 0;

    pictures += retrace && !in_retrace;
    in_retrace = retrace;
}

static unsigned tell_rate(void *context)
{
    (void)context;
    return rate;
}

static void count_tick(void *context)
{
    (void)context;
    overlapped = overlapped || in_tick;
    in_tick = true;
    ticks++;
    rate = next_rate;
    if (tick_ms > 0) {
        uint32_t start = host_time_ms();
        while (host_time_ms() - start < tick_ms) {
            watch_display();
        }
    }
    in_tick = false;
}

static void start_driver(unsigned ticks_a_second, unsigned length_ms)
{
    const host_sound_driver_t driver = {tell_rate, count_tick, NULL};

    host_stop_sound_driver();
    rate = next_rate = ticks_a_second;
    tick_ms = length_ms;
    ticks = 0;
    host_start_sound_driver(&driver);
}

static unsigned ticks_in(unsigned ms)
{
    unsigned before = ticks;

    host_sleep_ms(ms);
    return ticks - before;
}

static void test_rates(void)
{
    static const unsigned rates[] = {96, 140, 150};

    for (int i = 0; i < 3; i++) {
        start_driver(rates[i], 0);
        check_number((long)ticks_in(1000), (long)rates[i] - 2, (long)rates[i] + 2, "ticks a second");
    }
    next_rate = 50; /* the next tick changes it */
    host_sleep_ms(30);
    check_number((long)ticks_in(1000), 48, 52, "ticks after a change of the rate");
    next_rate = 0;
    host_sleep_ms(50);
    check_number((long)ticks_in(200), 0, 0, "ticks at rate 0");
}

static void test_lock(void)
{
    start_driver(96, 0);
    host_sleep_ms(50);
    host_lock_sound();
    host_lock_sound();
    host_unlock_sound();
    check_number((long)ticks_in(50), 0, 0, "ticks while locked");
    host_unlock_sound();
    check_number((long)ticks_in(9), 4, 7, "ticks made up for afterwards");
    host_lock_sound();
    host_sleep_ms(500);
    host_unlock_sound();
    check_number((long)ticks_in(30), 9, 14, "ticks made up for after half a second");
}

static void test_long_ticks(void)
{
    host_event_t event;

    start_driver(96, 30);
    uint32_t ms = host_time_ms();
    pictures = 0;
    while (host_time_ms() - ms < 1000) {
        watch_display();
    }
    check_number((long)pictures, 68, 72, "pictures in what the host calls a second, during long ticks");
    check(!overlapped, "no tick inside another");
    check(ticks > 20, "the long ticks ran");
    tick_ms = 8;
    send_byte(0x1E);
    send_byte(0x9E);
    check(host_poll_event(&event) && event.type == HOST_EVENT_KEY_DOWN, "a key goes down during ticks");
    check(host_poll_event(&event) && event.type == HOST_EVENT_KEY_UP, "and up");
}

/* The interrupt then comes in the middle of DOS. */
static void test_files(void)
{
    static uint8_t bytes[FILE_BYTES];
    bool same = true;

    start_driver(150, 1);
    for (int i = 0; i < FILE_BYTES; i++) {
        bytes[i] = (uint8_t)(i * 13 + i / 256);
    }
    FILE *file = fopen("BIG.BIN", "wb");
    check(file != NULL && fwrite(bytes, FILE_BYTES, 1, file) == 1 && fclose(file) == 0, "a file is written");
    memset(bytes, 0, sizeof bytes);
    file = fopen("BIG.BIN", "rb");
    check(file != NULL && fread(bytes, FILE_BYTES, 1, file) == 1 && fclose(file) == 0, "and read");
    for (int i = 0; i < FILE_BYTES; i++) {
        same = same && bytes[i] == (uint8_t)(i * 13 + i / 256);
    }
    check(same, "with the right content");
    check(ticks > 0, "ticks came meanwhile");
    remove("BIG.BIN");
}

static void test_chips(bool card)
{
    int others = inp(0x61) & 0x0C;

    check(host_has_chip(HOST_CHIP_OPL2) == card, card ? "the AdLib is found" : "there is no AdLib");
    check(host_has_chip(HOST_CHIP_SPEAKER_GATE), "there is a speaker");
    host_lock_sound();
    host_write_chip(HOST_CHIP_SPEAKER_DIVISOR, 0, 3000);
    host_write_chip(HOST_CHIP_SPEAKER_GATE, 0, 3);
    check(speaker_is_on(), "the speaker sounds");
    check_number(interval_of(2), 2900, 3000, "its divisor");
    host_write_chip(HOST_CHIP_SPEAKER_GATE, 0, 0);
    check(!speaker_is_on(), "and is silent");
    check((inp(0x61) & 0x0C) == others, "the port's other bits stay");
    host_unlock_sound();
}

static int test_all(bool card)
{
    char error[200] = "";

    host_stop_sound_driver(); /* before anything was started */
    check(host_init("test", error, sizeof error), "starts");
    test_chips(card);
    test_rates();
    test_lock();
    test_long_ticks();
    test_files();
    host_stop_sound_driver();
    host_stop_sound_driver();
    check_number((long)ticks_in(100), 0, 0, "ticks after the end");
    host_shutdown();
    printf("%s", results);
    return 0;
}

static int leave(const char *how)
{
    static const uint8_t channels[] = {0, 8};
    char error[200];

    host_set_picture_size(320, 240);
    if (!host_init("test", error, sizeof error)) {
        return 1;
    }
    atexit(host_shutdown);
    start_driver(96, 2);
    host_lock_sound();
    host_write_chip(HOST_CHIP_SPEAKER_DIVISOR, 0, 3000);
    host_write_chip(HOST_CHIP_SPEAKER_GATE, 0, 3);
    for (int i = 0; i < 2; i++) { /* a note on the AdLib's first and last channel */
        host_write_chip(HOST_CHIP_OPL2, (uint8_t)(0xA0 + channels[i]), 0x44);
        host_write_chip(HOST_CHIP_OPL2, (uint8_t)(0xB0 + channels[i]), 0x32);
    }
    host_unlock_sound();
    host_sleep_ms(50);
    if (strcmp(how, "abort") == 0) {
        abort();
    }
    if (strcmp(how, "error") == 0) {
        host_show_error("something went wrong");
    }
    return 0;
}

int main(int argc, char **argv)
{
    static const char usage[] = "usage: testdrv card | nocard | leave HOW\n"
                                "  card, nocard  check sound drivers; is there an AdLib card?\n"
                                "  leave HOW     end with a driver running by: return, abort, error\n";

    if (argc == 2 && strcmp(argv[1], "--help") == 0) {
        fputs(usage, stdout);
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "leave") == 0) {
        return leave(argv[2]);
    }
    if (argc == 2 && (strcmp(argv[1], "card") == 0 || strcmp(argv[1], "nocard") == 0)) {
        return test_all(strcmp(argv[1], "card") == 0);
    }
    fputs(usage, stderr);
    return 2;
}
