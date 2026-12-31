/* host.h: all that the game knows about the machine it runs on. */
#ifndef HOST_HOST_H
#define HOST_HOST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum host_event_type {
    HOST_EVENT_KEY_DOWN,
    HOST_EVENT_KEY_UP,
    HOST_EVENT_BUTTON_DOWN, /* only to a program that asked for the mouse */
    HOST_EVENT_BUTTON_UP,
    HOST_EVENT_QUIT
} host_event_type_t;

typedef enum host_button {
    HOST_BUTTON_LEFT,
    HOST_BUTTON_RIGHT
} host_button_t;

typedef struct host_event {
    host_event_type_t type;
    uint8_t scan_code; /* PC set 1, for key events. Hosts never send repeats. */
    uint8_t button; /* host_button_t, for button events */
    int16_t x, y; /* the place in the picture, for button events with HOST_MOUSE_PLACE */
} host_event_t;

/* Sound is measured in clocks of the PC's timer chip. A tick of the 18.2 Hz clock has 65536. */
enum {
    HOST_SOUND_CLOCKS = 1193182 /* a second */,
    HOST_MAX_TONES = 192
};

/* A square wave of HOST_SOUND_CLOCKS / divisor Hz; divisor 0 is silence. A sweep adds "step" to the divisor
 * "steps" - 1 times, and each divisor lasts step_clocks. A plain tone has 1 step. */
typedef struct host_tone {
    uint16_t divisor;
    int16_t step;
    uint16_t steps;
    uint32_t step_clocks;
} host_tone_t;

/* Defined by each program: what the host calls it in messages. */
typedef struct host_program {
    const char *command; /* "superkof" */
    const char *title; /* "Super Kof" */
} host_program_t;

extern const host_program_t host_program;

/* Takes an option that is the host's own, and its value: argv[*i] is the option, and *i is left at the last word taken.
 * False when it is none, or its value is wrong. Before host_init. */
bool host_take_option(int argc, char **argv, int *i);

/* Lines for a program's --help about those options and the host's keys; "" if it has none. */
const char *host_option_help(void);

/* The size of the pictures host_present gets: 320x200, unless this sets 320x240 before host_init. The screen's shape is
 * 4:3 either way. */
void host_set_picture_size(int width, int height);

/* Opens the screen. On failure returns false and fills error. */
bool host_init(const char *title, char *error, size_t error_size);
void host_shutdown(void);

/* Shows an image of colour numbers, of the size set. May wait for the display to be ready for the next picture. */
void host_present(const uint8_t *pixels, const uint8_t rgb[256][3]);

/* How many pictures a second the game means to show. Returns the display's refresh rate if host_present will wait for
 * the display, or 0 if the caller has to keep the pace itself. */
unsigned host_set_frame_rate(unsigned fps);

/* Takes the next event; false when none is waiting. */
bool host_poll_event(host_event_t *event);

typedef enum host_mouse_mode {
    HOST_MOUSE_OFF, /* at first: no events, and the system's pointer is as usual */
    HOST_MOUSE_MOTION, /* held in the window: only how far it moves counts */
    HOST_MOUSE_PLACE /* free, and its pointer is hidden over the picture. Begins in the picture's middle */
} host_mouse_mode_t;

/* Call it after host_init. */
bool host_has_mouse(void);

/* The same mode again does nothing. */
void host_set_mouse_mode(host_mouse_mode_t mode);

/* How far the mouse moved since the last question, as of the last event taken. Both ways it counts half pixels of a
 * 320x240 picture, however large that is shown: the way that takes a free pointer across the picture is 640. */
void host_take_mouse_motion(int *dx, int *dy);

/* Where the pointer is, in pixels of the picture and never outside it, as of the last event taken. */
void host_mouse_place(int *x, int *y);

/* Milliseconds since some fixed moment; wraps around. */
uint32_t host_time_ms(void);
void host_sleep_ms(unsigned ms);

/* Plays the tones at once, in place of what was playing. The host copies them; at most HOST_MAX_TONES. Goes on by
 * itself, whatever the game does. Nothing happens on a machine without sound. */
void host_play_sound(const host_tone_t *tones, int count, bool repeat);
void host_stop_sound(void);

/* Soft: plain tones fade in and out for a moment, where the PC's speaker clicks. Also changes what plays already. A
 * host that cannot do it does nothing. */
void host_soften_sound(bool soft);

/* A program's own sound driver, beside the tones above. The host calls tick rate() times a second, from its sound
 * thread or a timer interrupt, and asks for the rate again after each; 0: no ticks. */
typedef struct host_sound_driver {
    unsigned (*rate)(void *context);
    void (*tick)(void *context);
    void *context;
} host_sound_driver_t;

typedef enum host_chip {
    HOST_CHIP_OPL2, /* the AdLib card: reg, value */
    HOST_CHIP_SPEAKER_DIVISOR, /* value; starts the wave anew */
    HOST_CHIP_SPEAKER_GATE, /* value: port 61h; the speaker sounds when bits 0 and 1 are both set */
    HOST_CHIP_SPEAKER_PITCH /* value: a new divisor, from the wave's next half on */
} host_chip_t;

/* The host copies the driver. Without a sound device the ticks still come. */
void host_start_sound_driver(const host_sound_driver_t *driver);

/* No tick runs once it returns. Harmless when none was started. Call it before host_shutdown. */
void host_stop_sound_driver(void);

/* No tick runs until the unlock. Locks may be nested. */
void host_lock_sound(void);
void host_unlock_sound(void);

/* Is there such a chip? A host that emulates them has them all. Call it after host_init. */
bool host_has_chip(host_chip_t chip);

/* From a tick, or with the sound locked. */
void host_write_chip(host_chip_t chip, uint8_t reg, uint16_t value);

/* The program's own folder, ending in a separator, or "" if unknown. Works before host_init. */
const char *host_program_directory(void);

/* The art is about to be loaded, before host_init. A host on which this takes seconds says so. */
void host_show_loading(void);

/* Tells the user about a fatal problem. Works before host_init. */
void host_show_error(const char *message);

#endif
