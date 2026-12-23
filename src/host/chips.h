/* chips.h: the AdLib card's OPL2 and the PC's speaker in software, and the driver that plays on them, for hosts that
 * have neither. */
#ifndef HOST_CHIPS_H
#define HOST_CHIPS_H

#include "host/host.h"

typedef struct chips chips_t;

/* Silent, at this many samples a second. NULL when out of memory. */
chips_t *chips_new(unsigned sample_rate);
void chips_free(chips_t *c);

/* Counts from the next sample on. The OPL2 takes one write per sample, in order, as the original's programs wait about
 * as long after each. */
void chips_write(chips_t *c, host_chip_t chip, uint8_t reg, uint16_t value);

/* Writes the next samples, and calls the driver's ticks between them; NULL for none. */
void chips_render(chips_t *c, const host_sound_driver_t *driver, int16_t *samples, int count);

#endif
