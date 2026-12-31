/* test_host: the DOS host on a real (or emulated) PC. Run by tests/superkof/tools/test_dos.py.
 *
 *   test_host            checks the host while it runs, and what it leaves behind
 *   test_host keys       prints the keys that arrive in 6 seconds
 *   test_host save       writes down the state of the PC in STATE.TXT; "check" compares with it
 *   test_host leave HOW  starts the host with a sound and ends by: return, abort, assert, error
 *   test_host heard      prints at how many ticks the speaker sounded since typer.exe began
 *   test_host picture240 checks the pictures of 320x240; "picture240 slow" leaves out what a 386 is too slow for
 *
 *   test_host mouse      checks the mouse with the driver that is there; "mouse none" checks that there is none
 *   test_host clicks HOW prints for 8 seconds what the mouse does, asking 10 times a second; HOW: place, motion,
 *                        changing (from one to the other twice a second), late (off for the first 4 seconds)
 *
 *   test_host screen     prints what is on the text screen: there is no other way to see error messages
 *
 * Prints a line for each check, "ok" or "FAILED" in front. */
#include <assert.h>
#include <conio.h>
#include <dos.h>
#include <i86.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host/host.h"
#include "tests/common/dos/checks.h"

const host_program_t host_program = {"testhost", "Host test"};

enum {
    W = 320,
    H = 200,
    TALL_H = 240,
    PLANES = 4
};

/* The BIOS's keyboard buffer: offsets of its first key, and behind its last. */
static volatile uint16_t *const typed_first = (volatile uint16_t *)0x41A;
static volatile uint16_t *const typed_end = (volatile uint16_t *)0x41C;

static const host_tone_t long_note = {3000, 0, 1, 20 * HOST_SOUND_CLOCKS};
static uint8_t picture[W * TALL_H];
static uint8_t colors[256][3];

static uint32_t bios_ticks(void)
{
    return *(volatile uint32_t *)0x46C;
}

static int video_mode(void)
{
    return *(volatile uint8_t *)0x449;
}

static uint32_t ms_of_bios_ticks(unsigned ticks)
{
    uint32_t tick = bios_ticks();

    while (bios_ticks() == tick) {
    }
    uint32_t ms = host_time_ms();
    while (bios_ticks() - tick <= ticks) {
    }
    return host_time_ms() - ms;
}

/* The BIOS counts what the host tells it, so it cannot show that the host's clock is right. The display can: it has a
 * clock of its own, and begins 70.09 pictures a second. */
static uint32_t ms_of_pictures(int pictures)
{
    uint32_t ms = 0;

    for (int i = 0; i <= pictures; i++) {
        while ((inp(0x3DA) & 8) != 0) {
        }
        while ((inp(0x3DA) & 8) == 0) {
        }
        ms = i == 0 ? host_time_ms() : ms;
    }
    return host_time_ms() - ms;
}

static void test_clock(void)
{
    const host_tone_t sweep = {9000, 1, 2000, 35};

    check_number((long)ms_of_bios_ticks(50), 2735, 2757, "50 ticks in ms");
    check_number((long)ms_of_pictures(140), 1977, 2017, "140 pictures of the display in ms");
    host_play_sound(&sweep, 1, true);
    check_number((long)ms_of_bios_ticks(50), 2735, 2757, "50 ticks in ms during sweeps");
    check_number((long)ms_of_pictures(140), 1977, 2017, "140 pictures in ms during sweeps");
    uint32_t ms = host_time_ms();
    for (int i = 0; i < 400; i++) { /* changes of the timer's speed lose no time */
        host_play_sound(i % 2 == 0 ? &sweep : &long_note, 1, true);
        host_sleep_ms(3);
    }
    uint32_t tick = bios_ticks();
    check_number((long)(host_time_ms() - ms), 1200, 1700, "400 changes of sound in ms");
    check_number((long)ms_of_bios_ticks(20), 1090, 1107, "20 ticks in ms afterwards");
    check(bios_ticks() > tick, "the BIOS counts");
    ms = host_time_ms();
    host_sleep_ms(100);
    check_number((long)(host_time_ms() - ms), 100, 102, "a sleep of 100 ms");
    host_stop_sound();
}

static bool screen_shows(const uint8_t *pixels)
{
    return memcmp((const void *)0xA0000, pixels, W * H) == 0;
}

static bool colors_are_in_dac(void)
{
    bool same = true;

    outp(0x3C7, 0);
    for (int i = 0; i < 768; i++) {
        same = (uint8_t)inp(0x3C9) == colors[i / 3][i % 3] >> 2 && same;
    }
    return same;
}

static void test_picture(void)
{
    check_number(video_mode(), 0x13, 0x13, "video mode");
    for (int i = 0; i < W * H; i++) {
        picture[i] = (uint8_t)(i * 7 + i / W);
    }
    for (int i = 0; i < 256; i++) {
        colors[i][0] = (uint8_t)i;
        colors[i][1] = (uint8_t)(255 - i);
        colors[i][2] = (uint8_t)(i * 3);
    }
    host_present(picture, colors);
    check(screen_shows(picture), "the picture is in video memory");
    check(colors_are_in_dac(), "the colours are in the DAC");
    memset(picture + 77 * W, 5, W);
    picture[W * H - 1] ^= 1;
    host_present(picture, colors);
    check(screen_shows(picture), "changed rows reach video memory");
    uint32_t ms = host_time_ms();
    for (int i = 0; i < 35; i++) {
        host_present(picture, colors);
    }
    check_number((long)(host_time_ms() - ms), 480, 520, "35 pictures at 70 Hz in ms");
}

static unsigned page_shown(void)
{
    outp(0x3D4, 0x0C);
    unsigned start = (unsigned)inp(0x3D5) << 8;
    outp(0x3D4, 0x0D);
    return start | (unsigned)inp(0x3D5);
}

/* Is this picture on the page the display shows, or will from its next refresh? */
static bool tall_screen_shows(const uint8_t *pixels)
{
    const volatile uint8_t *page = (const volatile uint8_t *)0xA0000 + page_shown();
    bool same = true;

    for (int plane = 0; plane < PLANES; plane++) {
        outp(0x3CE, 4);
        outp(0x3CF, plane);
        for (int i = 0; i < W * TALL_H / PLANES; i++) {
            same = same && page[i] == pixels[i * PLANES + plane];
        }
    }
    return same;
}

static void test_tall_picture(bool slow)
{
    static uint8_t other[W * TALL_H];
    unsigned page;
    uint32_t ms;

    for (int i = 0; i < W * TALL_H; i++) {
        picture[i] = (uint8_t)(i * 7 + i / W);
        other[i] = (uint8_t)(i * 3 + 1);
    }
    host_present(picture, colors);
    page = page_shown();
    check(tall_screen_shows(picture), "the first picture");
    host_present(other, colors);
    check(tall_screen_shows(other), "the second picture");
    check(page_shown() != page, "it is on the other page");
    check_number((long)(page_shown() + page), 0x4B00, 0x4B00, "where the two pages begin");
    memset(picture + 77 * W, 5, W);
    picture[W * TALL_H - 1] ^= 1;
    host_present(picture, colors);
    check(tall_screen_shows(picture), "the third picture");

    page = page_shown();
    ms = host_time_ms();
    for (int i = 0; i < 50; i++) {
        host_present(picture, colors);
    }
    check(page_shown() == page, "the same picture stays on its page");
    if (!slow) {
        check_number((long)(host_time_ms() - ms), 0, 100, "showing it 50 times more in ms");
    }

    for (int i = 0; i < 256; i++) {
        colors[i][0] = (uint8_t)i;
        colors[i][1] = (uint8_t)(255 - i);
        colors[i][2] = (uint8_t)(i * 3);
    }
    host_present(picture, colors);
    check(colors_are_in_dac(), "new colours for the same picture");
    colors[9][1] ^= 0x80;
    host_present(other, colors);
    check(colors_are_in_dac() && tall_screen_shows(other), "new colours with a new picture");

    if (!slow) {
        ms = host_time_ms();
        for (int i = 0; i < 60; i++) {
            other[i * W] ^= 1;
            host_present(other, colors);
        }
        check_number((long)(host_time_ms() - ms), 980, 1030, "60 pictures in ms");
    }
}

static int test_picture240(bool slow)
{
    char error[200] = "";

    host_set_picture_size(W, TALL_H);
    bool started = host_init("test", error, sizeof error);
    check(started, started ? "starts" : error);
    if (started) {
        test_tall_picture(slow);
    }
    host_shutdown();
    check_number(video_mode(), 3, 3, "video mode at the end");
    printf("%s", results);
    return 0;
}

static void test_speaker(void)
{
    const host_tone_t tones[] = {
        {3000, 0, 1, HOST_SOUND_CLOCKS / 2}, {0, 0, 1, HOST_SOUND_CLOCKS / 10}, {7000, 0, 1, HOST_SOUND_CLOCKS / 2}};

    check(!speaker_is_on(), "silent at first");
    host_play_sound(tones, 3, false);
    check(speaker_is_on(), "a note sounds at once");
    check_number(interval_of(2), 2900, 3000, "the first note's divisor");
    while (speaker_is_on()) {
    }
    uint32_t ms = host_time_ms();
    while (!speaker_is_on()) {
    }
    check_number((long)(host_time_ms() - ms), 98, 102, "the rest in ms");
    check_number(interval_of(2), 6900, 7000, "the last note's divisor");
    host_sleep_ms(550);
    check(!speaker_is_on(), "silent after the last note");
    host_play_sound(&long_note, 1, true);
    host_stop_sound();
    check(!speaker_is_on(), "silent after a stop");
}

static void test_keyboard(void)
{
    host_event_t event;

    check(!host_poll_event(&event), "no key at first");
    send_byte(0x1E);
    send_byte(0x9E);
    check(host_poll_event(&event) && event.type == HOST_EVENT_KEY_DOWN && event.scan_code == 0x1E, "a key goes down");
    check(host_poll_event(&event) && event.type == HOST_EVENT_KEY_UP && event.scan_code == 0x1E, "and up");
    check(!host_poll_event(&event), "and no more");
}

static void test_bad_disk(void)
{
    uint32_t ms = host_time_ms();
    FILE *file = fopen("A:\\SCORE.DAT", "wb"); /* DOS would ask "Abort, Retry, Fail?" */

    check(file == NULL, "no file on a missing disk");
    check_number((long)(host_time_ms() - ms), 0, 5000, "ms to find that out");
}

static int test_all(void)
{
    char error[200] = "";
    uint32_t vector8 = *(volatile uint32_t *)0x20, vector9 = *(volatile uint32_t *)0x24;

    host_shutdown(); /* before anything was started */
    _disable();
    *typed_first = 0x1E; /* one key was typed while the game was loading */
    *typed_end = 0x20;
    _enable();
    check(host_init("test", error, sizeof error), "starts");
    check(host_set_frame_rate(30) == 0, "the game keeps the pace");
    test_clock();
    test_picture();
    test_speaker();
    test_keyboard();
    test_bad_disk();
    host_play_sound(&long_note, 1, true);
    host_shutdown();
    host_shutdown();
    check(!speaker_is_on(), "silent at the end");
    check(*typed_first == *typed_end, "DOS gets no key typed before the game");
    check_number(interval_of(0), 65000, 65535, "the timer's interval at the end");
    check_number(video_mode(), 3, 3, "video mode at the end");
    check(vector8 == *(volatile uint32_t *)0x20 && vector9 == *(volatile uint32_t *)0x24, "the vectors are back");
    check(strchr(host_program_directory(), ':') != NULL &&
              host_program_directory()[strlen(host_program_directory()) - 1] == '\\',
          host_program_directory());
    check(host_init("test", error, sizeof error), "starts again");
    host_shutdown();
    printf("%s", results);
    return 0;
}

static int print_keys(void)
{
    host_event_t event;
    char error[200];

    if (!host_init("test", error, sizeof error)) {
        return 1;
    }
    for (uint32_t ms = host_time_ms(); host_time_ms() - ms < 6000;) {
        if (host_poll_event(&event)) {
            size_t length = strlen(results);
            snprintf(results + length, sizeof results - length, "%s%d ", event.type == HOST_EVENT_KEY_UP ? "-" : "+",
                     event.scan_code);
        }
    }
    host_shutdown();
    printf("%s\n", results);
    return 0;
}

/* ---- the mouse ---- */

static union REGS call_driver(int function, int cx, int dx)
{
    union REGS regs;

    memset(&regs, 0, sizeof regs);
    regs.w.ax = (unsigned short)function;
    regs.w.cx = (unsigned short)cx;
    regs.w.dx = (unsigned short)dx;
    int386(0x33, &regs, &regs);
    return regs;
}

/* The driver puts the mouse there; the host must say so. */
static bool is_at(int driver_x, int driver_y, int x, int y)
{
    host_event_t event;
    int now_x, now_y;

    call_driver(4, driver_x, driver_y);
    host_sleep_ms(3);

    if (host_poll_event(&event)) {
        return false;
    }

    host_mouse_place(&now_x, &now_y);
    return now_x == x && now_y == y;
}

static int test_mouse(void)
{
    host_event_t event;
    char error[200];
    int x, y;

    host_set_picture_size(W, TALL_H);
    check(host_init("test", error, sizeof error), "starts");
    check(host_has_mouse(), "there is a mouse");
    host_set_mouse_mode(HOST_MOUSE_PLACE);
    host_mouse_place(&x, &y);
    check(x == W / 2 && y == TALL_H / 2, "begins in the middle");
    check(is_at(638, 479, W - 1, TALL_H - 1), "the last place");
    check(is_at(0, 0, 0, 0), "the first place");
    check(is_at(100, 60, 50, 30), "a place between");
    host_set_mouse_mode(HOST_MOUSE_PLACE);
    host_mouse_place(&x, &y);
    check(x == 50 && y == 30, "the same mode again leaves it there");

    uint32_t ms = host_time_ms();

    for (int i = 0; i < 1000; i++) {
        if (host_poll_event(&event)) {
            check(false, "no event");
        }
    }

    check_number((long)(host_time_ms() - ms), 0, 100, "ms for 1000 questions");
    host_set_mouse_mode(HOST_MOUSE_OFF);
    check(!host_poll_event(&event), "no event when it is off");
    host_shutdown();
    call_driver(4, 639, 479);
    check(call_driver(3, 0, 0).w.dx <= 199, "the driver is as it was");
    printf("%s", results);
    return 0;
}

/* Once with a driver that says there is none, or as it is, and once without any. */
static int test_no_mouse(void)
{
    volatile uint32_t *vector = (volatile uint32_t *)(0x33 * 4);
    uint32_t before = *vector;
    host_event_t event;
    char error[200];

    for (int i = 0; i < 2; i++) {
        *vector = i == 0 ? before : 0;
        check(host_init("test", error, sizeof error), "starts");
        check(!host_has_mouse(), "there is no mouse");
        host_set_mouse_mode(HOST_MOUSE_PLACE);
        host_sleep_ms(3);
        check(!host_poll_event(&event), "no event");
        host_shutdown();
    }

    *vector = before;
    printf("%s", results);
    return 0;
}

static void note(const char *what, int x, int y)
{
    size_t length = strlen(results);

    snprintf(results + length, sizeof results - length, "%s %d,%d\n", what, x, y);
}

static void note_events(bool has_place)
{
    static const char *const names[2][2] = {{"left", "Left up"}, {"right", "Right up"}};
    host_event_t event;

    while (host_poll_event(&event)) {
        if (event.type == HOST_EVENT_BUTTON_DOWN || event.type == HOST_EVENT_BUTTON_UP) {
            int x = event.x, y = event.y;

            if (has_place) {
                host_mouse_place(&x, &y);
            }

            note(names[event.button][event.type == HOST_EVENT_BUTTON_UP], has_place ? event.x : 0,
                 has_place ? event.y : 0);

            if (x != event.x || y != event.y) { /* the place as of the last event taken is the event's */
                note("but the mouse is at", x, y);
            }
        }
    }
}

static host_mouse_mode_t mode_of(const char *how, uint32_t ms)
{
    if (strcmp(how, "changing") == 0) {
        return ms / 500 % 2 == 0 ? HOST_MOUSE_PLACE : HOST_MOUSE_MOTION;
    }

    if (strcmp(how, "late") == 0) {
        return ms < 4000 ? HOST_MOUSE_OFF : HOST_MOUSE_MOTION;
    }

    return strcmp(how, "place") == 0 ? HOST_MOUSE_PLACE : HOST_MOUSE_MOTION;
}

static int print_clicks(const char *how)
{
    bool has_place = strcmp(how, "place") == 0;

    volatile uint16_t *calls = (volatile uint16_t *)0x4F2; /* typer.exe counts them */
    host_event_t event;
    char error[200];
    int x, y, last_x = 0, last_y = 0;

    *calls = 0;
    host_set_picture_size(W, TALL_H);

    if (!host_init("test", error, sizeof error)) {
        return 1;
    }

    for (int i = 0; i < 50; i++) {
        host_sleep_ms(2);
        host_poll_event(&event);
    }

    host_shutdown();
    check(*calls == 0, "a program without a mouse does not call the driver");
    host_init("test", error, sizeof error);

    for (uint32_t ms = host_time_ms(); host_time_ms() - ms < 8000;) {
        host_set_mouse_mode(mode_of(how, host_time_ms() - ms));
        host_sleep_ms(100);
        note_events(has_place);

        if (has_place) {
            host_mouse_place(&x, &y);
        } else {
            host_take_mouse_motion(&x, &y);
        }

        if (x != last_x || y != last_y) {
            note(has_place ? "at" : "moved", x, y);
        }

        last_x = has_place ? x : 0;
        last_y = has_place ? y : 0;
    }

    host_shutdown();
    printf("%s", results);
    return 0;
}

static int save_or_check(bool save)
{
    uint32_t now[3], before[3] = {0, 0, 0};
    FILE *file = fopen("STATE.TXT", save ? "wb" : "rb");

    memcpy(now, (const void *)0x20, 8); /* the vectors of interrupts 8 and 9 */
    memcpy(&now[2], (const void *)0x90, 4); /* and of critical errors */
    if (file == NULL) {
        return 1;
    }
    if (save) {
        fwrite(now, sizeof now, 1, file);
    } else {
        check(fread(before, sizeof before, 1, file) == 1 && memcmp(now, before, sizeof now) == 0, "vectors");
        check_number(interval_of(0), 65000, 65535, "timer");
        check_number(video_mode(), 3, 3, "video mode");
        check(!speaker_is_on(), "silent");
        printf("%s", results);
    }
    fclose(file);
    return 0;
}

static int print_screen(void)
{
    const char *screen = (const char *)0xB8000;

    for (int y = 0; y < 25; y++) {
        for (int x = 0; x < 80; x++) {
            putchar(screen[(y * 80 + x) * 2]);
        }
        putchar('\n');
    }
    return 0;
}

static int leave(const char *how)
{
    char error[200];

    if (!host_init("test", error, sizeof error)) {
        return 1;
    }
    atexit(host_shutdown);
    host_play_sound(&long_note, 1, true);
    host_sleep_ms(50);
    if (strcmp(how, "abort") == 0) {
        abort();
    }
    assert(strcmp(how, "assert") != 0);
    if (strcmp(how, "error") == 0) {
        host_show_error("something went wrong");
    }
    return 0;
}

static void print_usage(FILE *out)
{
    fputs("usage: testhost [keys | save | check | leave HOW | screen | heard | picture240 [slow] |\n"
          "                 mouse [none] | clicks HOW]\n"
          "  (nothing)  check the host while it runs, and what it leaves behind\n"
          "  keys       print the keys that arrive in 6 seconds\n"
          "  save       write down the state of the PC; check compares with it\n"
          "  leave HOW  start the host with a sound and end by: return, abort, assert, error\n"
          "  screen     print what is on the text screen\n"
          "  heard      print at how many ticks of the BIOS the speaker sounded since typer.exe began\n"
          "  picture240 check pictures of 320x240; slow: without what a 386 is too slow for\n"
          "  mouse      check the mouse with the driver that is there; none: check that there is none\n"
          "  clicks HOW print for 8 seconds what the mouse does; HOW: place, motion, changing, late\n",
          out);
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--help") == 0) {
        print_usage(stdout);
        return 0;
    }

    if ((argc == 2 || (argc == 3 && strcmp(argv[2], "slow") == 0)) && strcmp(argv[1], "picture240") == 0) {
        return test_picture240(argc == 3);
    }
    if (argc == 2 && strcmp(argv[1], "mouse") == 0) {
        return test_mouse();
    }
    if (argc == 3 && strcmp(argv[1], "mouse") == 0 && strcmp(argv[2], "none") == 0) {
        return test_no_mouse();
    }
    if (argc == 3 && strcmp(argv[1], "clicks") == 0) {
        return print_clicks(argv[2]);
    }
    if (argc == 3 && strcmp(argv[1], "leave") == 0) {
        return leave(argv[2]);
    }
    if (argc == 2 && strcmp(argv[1], "keys") == 0) {
        return print_keys();
    }
    if (argc == 2 && strcmp(argv[1], "heard") == 0) {
        printf("%u\n", *(volatile uint16_t *)0x4F0);
        return 0;
    }
    if (argc == 2 && strcmp(argv[1], "screen") == 0) {
        return print_screen();
    }
    if (argc == 2 && (strcmp(argv[1], "save") == 0 || strcmp(argv[1], "check") == 0)) {
        return save_or_check(strcmp(argv[1], "save") == 0);
    }
    if (argc > 1) {
        print_usage(stderr);
        return 2;
    }
    return test_all();
}
