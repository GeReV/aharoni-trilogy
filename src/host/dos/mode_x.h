/* mode_x.h: 320x240 on a VGA, on two pages that take turns, as The Skateboard Kid shows its picture. */
#ifndef HOST_DOS_MODE_X_H
#define HOST_DOS_MODE_X_H

#include <stdbool.h>
#include <stdint.h>

enum {
    MODE_X_W = 320,
    MODE_X_H = 240
};

/* From mode 13h. Both pages are black then. */
void mode_x_set(void);

/* Draws into the hidden page. The display must have left it: see mode_x_turn. */
void mode_x_draw(const uint8_t *pixels);

/* Is this the picture of the page that is shown? */
bool mode_x_shows(const uint8_t *pixels);

/* Shows the page just drawn. The display does so at its next refresh. */
void mode_x_turn(void);

#endif
