/* host_headless.h: a host without screen or keyboard, for tests. Time passes only when the game sleeps. */
#ifndef HOST_HEADLESS_H
#define HOST_HEADLESS_H

#include "host/host.h"

/* Queues an event that arrives after delay_ms. Events must be queued in the order they arrive. */
void headless_push(host_event_type_t type, uint8_t scan_code, uint32_t delay_ms);

/* The same for the mouse. There is none until this says so. */
void headless_set_mouse(bool present);
void headless_push_button(host_event_type_t type, host_button_t button, uint32_t delay_ms);
void headless_push_motion(int dx, int dy, uint32_t delay_ms);
void headless_push_place(int x, int y, uint32_t delay_ms);
host_mouse_mode_t headless_mouse_mode(void);

void headless_advance(uint32_t ms);

/* The program ends with exit code 4 when this much time passes: a game that waits for ever must not hang a test.
 * One hour unless set. */
void headless_set_time_limit(uint32_t ms);

int headless_present_count(void);

/* The last picture shown, colour numbers in the size the program set; NULL before the first. */
const uint8_t *headless_last_pixels(void);

/* Its 256 colours. */
const uint8_t (*headless_last_rgb(void))[3];

/* Called after each picture; NULL for nothing. */
void headless_on_present(void (*callback)(void));

/* How long showing a picture takes, as on a slow computer. 0 unless set. */
void headless_set_present_time(uint32_t ms);

/* A display: showing a picture waits for the next refresh. 0, as it is at first: no waiting. Set it before the game
 * asks for its frame rate. */
void headless_set_refresh_rate(unsigned rate);

/* Called for each sound the game starts, and with NULL, 0, false when it stops them; NULL for nothing. */
void headless_on_sound(void (*callback)(const host_tone_t *tones, int count, bool repeat));

/* What the game last told host_soften_sound. */
bool headless_sound_is_soft(void);

/* Called for each write of the sound driver to a chip; NULL for nothing. The driver's ticks come while time passes. */
void headless_on_chip_write(void (*callback)(host_chip_t chip, uint8_t reg, uint16_t value));

/* How many locks of the sound are not undone. */
int headless_sound_lock_depth(void);

/* Is a sound driver started and not stopped? */
bool headless_has_sound_driver(void);

int headless_shutdown_count(void);

#endif
