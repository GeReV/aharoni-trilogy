/* random.h: Turbo Pascal 6's random numbers. */
#ifndef COMMON_RANDOM_H
#define COMMON_RANDOM_H

#include <stdint.h>

/* 0 to limit - 1; 0 when limit is 0. */
uint16_t random_below(uint32_t *seed, uint16_t limit);

#endif
