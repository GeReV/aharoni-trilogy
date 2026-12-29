/* wait.h: everything that waits. While it waits it shows the shown page, takes the events of keyboard and mouse, and
 * presses a held key again. With the trace runner's hook it does none of that: the hook is called instead. */
#ifndef ISLE_GAME_WAIT_H
#define ISLE_GAME_WAIT_H

#include "isle/game/game.h"

enum {
    REPEAT_DELAY_MS = 500,
    REPEAT_INTERVAL_MS = 91,
    UNROLL_STEP_MS = 30, /* the original drew these two as fast as it could */
    REVEAL_STEP_MS = 16
};

/* Until as many ticks of the 18.2 Hz clock as the game's speed asks have passed since the last wait, comparing the low
 * bytes of its count. The mouse is free. eng_WaitSpeed, ISLE 1f50:0528 */
void wait_speed(game_t *g);

/* The same between two turns on an island: the mouse is held in the window and moves the dragon. */
void wait_turn(game_t *g);

/* eng_WaitTwoTicks, ISLE 1f50:0567, and eng_WaitTick, ISLE 1f50:05a0 */
void wait_two_ticks(game_t *g);
void wait_tick(game_t *g);

/* Delay. Nothing in a trace. */
void wait_ms(game_t *g, unsigned ms);

/* For a key, but not longer than so many rounds of wait_speed. eng_WaitKey, ISLE 1f50:384b */
void wait_key_rounds(game_t *g, int rounds);

/* eng_WaitKeyOrClick, ISLE 1f50:387b, and WaitKeyOrClick, ISLE 1000:0abc */
void wait_key_or_click(game_t *g);

/* The next key in the queue, waiting for one if there is none. kbd_ReadKey, ISLE 24ad:00e4 */
uint8_t wait_key(game_t *g);

/* One round of a loop in which the player chooses: shows the page and takes events, but none after the press or release
 * of a button, so that the loop sees each. */
void wait_choice(game_t *g);

#endif
