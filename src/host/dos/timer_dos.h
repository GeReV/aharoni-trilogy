/* timer_dos.h: the PC's timer interrupt. It keeps the time and plays the sound. */
#ifndef HOST_DOS_TIMER_DOS_H
#define HOST_DOS_TIMER_DOS_H

#include <stdbool.h>
#include <stdint.h>

#include "host/host.h"

void timer_dos_start(void);

/* Silences the speaker and gives the timer back to the BIOS. Does nothing if it was not started. */
void timer_dos_stop(void);

uint32_t timer_dos_ms(void);

/* hook runs at the end of each timer interrupt, which is acknowledged by then, with the clocks that passed. Interrupts
 * are off; it may turn them on, and is then called again inside itself. on_stop runs when the timer is given back. NULL
 * for neither. */
void timer_dos_set_hook(void (*hook)(uint32_t clocks), void (*on_stop)(void));

void timer_dos_play(const host_tone_t *tones, int count, bool repeat);
void timer_dos_silence(void);

#endif
