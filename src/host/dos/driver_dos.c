/* The DOS host's part for programs with their own sound driver: its ticks come from the timer interrupt, and what it
 * writes goes to the PC's chips. */
#include <conio.h>
#include <i86.h>
#include <stddef.h>

#include "host/dos/timer_dos.h"
#include "host/host.h"

enum {
    ADLIB = 0x388, /* ports: the register's number, or the status; the next one takes the value */
    SPEAKER_DATA = 0x42,
    TIMER_CONTROL = 0x43,
    SPEAKER_MODE = 0xB6, /* a square wave */
    SPEAKER_GATE = 0x61,
    GATE_BITS = 3,

    WAIT_AFTER_REG = 6, /* reads of the port: the chip is slow. As snd_AdlibWrite */
    WAIT_AFTER_VALUE = 35,

    CARD_TIMER = 2, /* the AdLib's registers */
    CARD_TIMER_CONTROL = 4,
    KEY_ON = 0xB0,
    CHANNELS = 9,
    TIMER_FLAGS = 0xE0, /* of the status */
    TIMER_OVER = 0xC0,
    CARD_WAIT_READS = 1000, /* of the port take longer than the 80 us that the card's timer needs */

    MOST_OWED = HOST_SOUND_CLOCKS / 10 /* clocks: ticks that are later than this never come */
};

static host_sound_driver_t driver;
static volatile bool running;
static volatile int lock_depth;

/* These belong to the interrupt. */
static volatile bool in_tick;
static volatile uint32_t waiting; /* clocks that passed and are not in "owed" yet */
static uint32_t owed;             /* clocks times the rate; a tick takes HOST_SOUND_CLOCKS of it */

static void write_adlib(uint8_t reg, uint8_t value)
{
    outp(ADLIB, reg);
    for (int i = 0; i < WAIT_AFTER_REG; i++) {
        (void)inp(ADLIB);
    }
    outp(ADLIB + 1, value);
    for (int i = 0; i < WAIT_AFTER_VALUE; i++) {
        (void)inp(ADLIB);
    }
}

/* At most one tick an interrupt, so that the program runs on even if ticks are slow. It runs with interrupts on: it
 * can take longer than the time between two of them, and neither time nor keys may be lost. */
static void run_tick(uint32_t clocks)
{
    waiting += clocks;
    if (waiting > MOST_OWED) {
        waiting = MOST_OWED;
    }
    if (!running || in_tick || lock_depth > 0) {
        return;
    }

    unsigned rate = driver.rate(driver.context);

    owed += waiting * rate;
    waiting = 0;
    if (owed > MOST_OWED * rate) {
        owed = MOST_OWED * rate;
    }
    if (owed < HOST_SOUND_CLOCKS) {
        return;
    }
    owed -= HOST_SOUND_CLOCKS;
    in_tick = true;
    _enable();
    driver.tick(driver.context);
    _disable();
    in_tick = false;
}

/* However the program ends: the card would play its last notes for ever. */
static void silence(void)
{
    running = false;
    for (int channel = 0; channel < CHANNELS; channel++) {
        write_adlib((uint8_t)(KEY_ON + channel), 0);
    }
    outp(SPEAKER_GATE, inp(SPEAKER_GATE) & ~GATE_BITS);
}

void host_start_sound_driver(const host_sound_driver_t *new_driver)
{
    host_stop_sound_driver();
    driver = *new_driver;
    waiting = 0;
    owed = 0;
    running = true;
    timer_dos_set_hook(run_tick, silence);
}

void host_stop_sound_driver(void)
{
    if (!running) {
        return;
    }
    silence();
    timer_dos_set_hook(NULL, NULL);
}

/* Not by turning interrupts off, which would lose time: ticks wait, and are made up for. */
void host_lock_sound(void)
{
    lock_depth++;
}

void host_unlock_sound(void)
{
    lock_depth--;
}

/* An AdLib's timer raises flags in its status when it is over. */
static bool find_adlib(void)
{
    write_adlib(CARD_TIMER_CONTROL, 0x60); /* stop both timers */
    write_adlib(CARD_TIMER_CONTROL, 0x80); /* clear the flags */
    int before = inp(ADLIB) & TIMER_FLAGS;

    write_adlib(CARD_TIMER, 0xFF);
    write_adlib(CARD_TIMER_CONTROL, 0x21); /* start the first */
    for (int i = 0; i < CARD_WAIT_READS; i++) {
        (void)inp(ADLIB);
    }
    int after = inp(ADLIB) & TIMER_FLAGS;

    write_adlib(CARD_TIMER_CONTROL, 0x60);
    write_adlib(CARD_TIMER_CONTROL, 0x80);
    return before == 0 && after == TIMER_OVER;
}

bool host_has_chip(host_chip_t chip)
{
    static bool looked, has_adlib;

    if (chip != HOST_CHIP_OPL2) {
        return true;
    }
    if (!looked) {
        host_lock_sound();
        has_adlib = find_adlib();
        host_unlock_sound();
        looked = true;
    }
    return has_adlib;
}

void host_write_chip(host_chip_t chip, uint8_t reg, uint16_t value)
{
    switch (chip) {
    case HOST_CHIP_OPL2:
        write_adlib(reg, (uint8_t)value);
        break;
    case HOST_CHIP_SPEAKER_DIVISOR:
        outp(TIMER_CONTROL, SPEAKER_MODE);
        outp(SPEAKER_DATA, value & 0xFF);
        outp(SPEAKER_DATA, value >> 8);
        break;
    case HOST_CHIP_SPEAKER_PITCH: /* without the control word the wave goes on */
        outp(SPEAKER_DATA, value & 0xFF);
        outp(SPEAKER_DATA, value >> 8);
        break;
    case HOST_CHIP_SPEAKER_GATE:
        outp(SPEAKER_GATE, (inp(SPEAKER_GATE) & ~GATE_BITS) | (value & GATE_BITS));
        break;
    }
}
