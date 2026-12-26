/* checks.h: what the test programs for the DOS host share. A program uses all of it. */
#ifndef TESTS_COMMON_DOS_CHECKS_H
#define TESTS_COMMON_DOS_CHECKS_H

#include <conio.h>
#include <i86.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "host/host.h"

static char results[4000]; /* shown at the end: the screen is in graphics mode until then */

static void check(bool ok, const char *what)
{
    size_t length = strlen(results);

    snprintf(results + length, sizeof results - length, "%s %s\n", ok ? "ok" : "FAILED", what);
}

static void check_number(long value, long from, long to, const char *what)
{
    char text[120];

    snprintf(text, sizeof text, "%s: %ld (%ld to %ld)", what, value, from, to);
    check(value >= from && value <= to, text);
}

/* The largest count of a timer channel that is seen: its interval, nearly. */
static unsigned interval_of(int channel)
{
    unsigned largest = 0;

    for (int i = 0; i < 20000; i++) {
        _disable();
        outp(0x43, channel << 6);
        unsigned count = inp(0x40 + channel);
        count |= (unsigned)inp(0x40 + channel) << 8;
        _enable();
        largest = count > largest ? count : largest;
    }
    return largest;
}

static bool speaker_is_on(void)
{
    return (inp(0x61) & 3) == 3;
}

/* Makes the keyboard controller act as if a key had sent this. */
static void send_byte(uint8_t byte)
{
    while (inp(0x64) & 2) {
    }
    outp(0x64, 0xD2);
    while (inp(0x64) & 2) {
    }
    outp(0x60, byte);
    host_sleep_ms(20);
}

#endif
