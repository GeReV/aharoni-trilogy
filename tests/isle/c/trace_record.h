/* trace_record.h: the state of the C game in the form of the original's memory; tools/isle/trace_format.py describes it. */
#ifndef ISLE_TRACE_RECORD_H
#define ISLE_TRACE_RECORD_H

#include <stddef.h>

#include "isle/game/game.h"

enum {
    TRACE_RECORD_SIZE = 40673
};

/* Returns how many bytes it wrote, or would have written: TRACE_RECORD_SIZE, or the program is wrong. */
size_t trace_record_make(const game_t *g, game_place_t place, uint8_t bytes[TRACE_RECORD_SIZE]);

#endif
