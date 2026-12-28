#include "host/headless/host_headless.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    MAX_EVENTS = 2048,
    PICTURE_W = 320,
    MAX_PICTURE_H = 240
};

typedef struct timed_event {
    host_event_t event;
    uint32_t at_ms;
} timed_event_t;

static timed_event_t events[MAX_EVENTS];
static int event_count;
static uint32_t now_ms;
static uint32_t time_limit_ms = 60u * 60u * 1000u;
static int present_count, shutdown_count;
static uint8_t last_pixels[PICTURE_W * MAX_PICTURE_H];
static uint8_t last_rgb[256][3];
static int picture_h = 200;
static void (*present_callback)(void);
static void (*sound_callback)(const host_tone_t *tones, int count, bool repeat);
static bool soft_sound;
static uint32_t present_time_ms;
static unsigned refresh_rate;
static host_sound_driver_t driver;
static bool has_driver;
static bool in_tick;
static int lock_depth;
static unsigned tick_rate, tick_owed; /* thousandths of a tick */
static void (*chip_callback)(host_chip_t chip, uint8_t reg, uint16_t value);

static void ask_rate(void)
{
    unsigned rate = driver.rate(driver.context);

    if (rate != tick_rate) {
        tick_rate = rate;
        tick_owed = 0;
    }
}

/* All time passes here, and the sound driver runs in it. */
static void pass_time(uint32_t ms)
{
    if (!has_driver || in_tick) {
        now_ms += ms;
        return;
    }

    for (uint32_t i = 0; i < ms; i++) {
        now_ms++;
        ask_rate();
        tick_owed += tick_rate;

        while (tick_rate > 0 && tick_owed >= 1000) {
            tick_owed -= 1000;
            in_tick = true;
            driver.tick(driver.context);
            in_tick = false;
            ask_rate();
        }
    }
}

void headless_push(host_event_type_t type, uint8_t scan_code, uint32_t delay_ms)
{
    assert(event_count < MAX_EVENTS);
    events[event_count].event.type = type;
    events[event_count].event.scan_code = scan_code;
    events[event_count].at_ms = now_ms + delay_ms;
    event_count++;
}

void headless_advance(uint32_t ms)
{
    pass_time(ms);
}

void headless_set_time_limit(uint32_t ms)
{
    time_limit_ms = ms;
}

int headless_present_count(void)
{
    return present_count;
}

const uint8_t *headless_last_pixels(void)
{
    return present_count > 0 ? last_pixels : NULL;
}

const uint8_t (*headless_last_rgb(void))[3]
{
    return present_count > 0 ? (const uint8_t(*)[3])last_rgb : NULL;
}

void headless_on_present(void (*callback)(void))
{
    present_callback = callback;
}

void headless_on_sound(void (*callback)(const host_tone_t *tones, int count, bool repeat))
{
    sound_callback = callback;
}

void headless_set_present_time(uint32_t ms)
{
    present_time_ms = ms;
}

void headless_set_refresh_rate(unsigned rate)
{
    refresh_rate = rate;
}

int headless_shutdown_count(void)
{
    return shutdown_count;
}

/* NOLINTNEXTLINE(readability-non-const-parameter): other hosts change i */
bool host_take_option(int argc, char **argv, int *i)
{
    (void)argc;
    (void)argv;
    (void)i;
    return false;
}

const char *host_option_help(void)
{
    return "";
}

void host_set_picture_size(int width, int height)
{
    assert(width == PICTURE_W && (height == 200 || height == MAX_PICTURE_H));
    (void)width;
    picture_h = height;
}

/* NOLINTNEXTLINE(readability-non-const-parameter): host.h declares it for every host; the others write the error */
bool host_init(const char *title, char *error, size_t error_size)
{
    (void)title;
    (void)error;
    (void)error_size;
    return true;
}

void host_shutdown(void)
{
    shutdown_count++;
}

unsigned host_set_frame_rate(unsigned fps)
{
    return fps <= refresh_rate ? refresh_rate : 0;
}

void host_present(const uint8_t *pixels, const uint8_t rgb[256][3])
{
    memcpy(last_rgb, rgb, sizeof last_rgb);
    memcpy(last_pixels, pixels, (size_t)PICTURE_W * (size_t)picture_h);
    present_count++;
    pass_time(present_time_ms);
    if (refresh_rate > 0) {
        uint64_t refresh = (uint64_t)now_ms * refresh_rate / 1000 + 1;
        pass_time((uint32_t)((refresh * 1000 + refresh_rate - 1) / refresh_rate) - now_ms);
    }
    if (present_callback != NULL) {
        present_callback();
    }
}

bool host_poll_event(host_event_t *event)
{
    if (event_count == 0 || events[0].at_ms > now_ms) {
        return false;
    }
    *event = events[0].event;
    event_count--;
    for (int i = 0; i < event_count; i++) {
        events[i] = events[i + 1];
    }
    return true;
}

uint32_t host_time_ms(void)
{
    return now_ms;
}

void host_sleep_ms(unsigned ms)
{
    pass_time(ms);
    if (now_ms > time_limit_ms) {
        fprintf(stderr, "headless host: time limit reached\n");
        exit(4);
    }
}

void host_play_sound(const host_tone_t *tones, int count, bool repeat)
{
    if (sound_callback != NULL) {
        sound_callback(tones, count, repeat);
    }
}

void host_stop_sound(void)
{
    host_play_sound(NULL, 0, false);
}

void host_soften_sound(bool soft)
{
    soft_sound = soft;
}

void host_start_sound_driver(const host_sound_driver_t *new_driver)
{
    driver = *new_driver;
    has_driver = true;
    tick_rate = tick_owed = 0;
}

void host_stop_sound_driver(void)
{
    has_driver = false;
}

void host_lock_sound(void)
{
    lock_depth++;
}

void host_unlock_sound(void)
{
    assert(lock_depth > 0);
    lock_depth--;
}

bool host_has_chip(host_chip_t chip)
{
    (void)chip;
    return true;
}

void host_write_chip(host_chip_t chip, uint8_t reg, uint16_t value)
{
    assert(in_tick || lock_depth > 0);

    if (chip_callback != NULL) {
        chip_callback(chip, reg, value);
    }
}

void headless_on_chip_write(void (*callback)(host_chip_t chip, uint8_t reg, uint16_t value))
{
    chip_callback = callback;
}

int headless_sound_lock_depth(void)
{
    return lock_depth;
}

bool headless_has_sound_driver(void)
{
    return has_driver;
}

bool headless_sound_is_soft(void)
{
    return soft_sound;
}

const char *host_program_directory(void)
{
    return "";
}

void host_show_loading(void)
{
}

void host_show_error(const char *message)
{
    fprintf(stderr, "%s\n", message);
}
