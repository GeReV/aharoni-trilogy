#include "isle/game/effects.h"

#include <assert.h>

#include "isle/game/object_table.h"

enum {
    LAST_BLAST_FRAME = 5,
    FASTEST_FALL = 8
};

/* A puff, a small animation that counts down, or a piece of debris that flies in a curve. */
void turn_particle(object_t *o)
{
    if (o->mode == MODE_PUFF) {
        o->extra.unit.follow--;

        if (o->extra.unit.follow == 0) {
            o->kind = KIND_FREE;
        }
    } else if (o->mode == MODE_DUCH) {
        if (o->frame == 0) {
            o->kind = KIND_FREE;
        } else {
            o->frame--;
        }
    } else {
        o->x = (int16_t)(o->x + o->step_x);
        o->extra.air.height = (int16_t)(o->extra.air.height - o->step_y);
        o->step_y = (int16_t)(o->step_y + 2);

        if (o->step_y > FASTEST_FALL) {
            o->kind = KIND_FREE;
        }
    }
}

/* One of a falling building is only a picture. */
void turn_blast(game_t *g, int number)
{
    object_t *o = object_at(g, number);

    assert((o->frame != 0 || o->mode == MODE_BUZZER) && "explosions are not written yet");
    o->frame++;

    if (o->frame == LAST_BLAST_FRAME) {
        o->kind = KIND_FREE;
    }
}
