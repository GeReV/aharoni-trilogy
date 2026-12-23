/* wait.h: everything that waits. While it waits it shows the shown page, or smooth motion's pictures (motion.h), takes
 * the keyboard's events, presses a held key again, switches the improvements with F6, F8 and F9, and runs the sound
 * driver for the time that passed, a second's worth at most. With the trace runner's hooks it does none of that: an
 * update is a call of the hook, and a fade step two ticks of the sound. */
#ifndef SKATE_GAME_WAIT_H
#define SKATE_GAME_WAIT_H

#include <stdbool.h>
#include <stdint.h>

#include "skate/game/game.h"

enum {
    PASS_MS = 55,            /* a picture of a scene that has no pace: the original ran those as fast as it could */
    FADE_STEPS_PER_SECOND = 60, /* a fade step waits for the vertical retrace */
    REPEAT_DELAY_MS = 500,
    REPEAT_INTERVAL_MS = 91
};

/* Until two ticks of the 18.2 Hz clock have passed since the last update, comparing the low bytes of the count.
 * eng_WaitNextFrame, SKATE 1c62:0d09 */
void wait_frame(game_t *g);

/* Shows the page drawn on, then waits for the next update. eng_ShowPageAndWait, SKATE 1c62:05ac */
void wait_show_page(game_t *g);

/* Shows the page drawn on, then waits PASS_MS: the fireworks of the end and of the name entry. */
void wait_show_pass(game_t *g);

/* Returns early when a key is waiting. eng_WaitFramesOrKey, SKATE 1c62:0d44 */
void wait_frames_or_key(game_t *g, int frames);

/* The next key in the queue, waiting for one if there is none. kbd_ReadScan, SKATE 1f8b:00d5 */
uint8_t wait_key(game_t *g);

/* Colours first to last at level / 256 of their saved brightness, at the next retrace.
 * vga_SetPaletteLevel, SKATE 1ab3:19e3 */
void wait_palette_level(game_t *g, uint8_t level, uint8_t first, uint8_t last);

/* vga_FadeIn, SKATE 1ab3:1a67 */
void wait_fade_in(game_t *g, uint8_t first, uint8_t last);

/* vga_FadeOut, SKATE 1ab3:1a36 */
void wait_fade_out(game_t *g, uint8_t first, uint8_t last);

#endif
