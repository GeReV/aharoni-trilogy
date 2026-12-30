#include "isle/game/effects.h"

#include <stdlib.h>

#include "isle/game/fight.h"
#include "isle/game/object_table.h"
#include "isle/game/repairs.h"

enum {
    LAST_BLAST_FRAME = 5,
    FASTEST_FALL = 8,
    IMAGE_BLAST = 23,
    IMAGE_ARROW = 105,
    FRAME_HIT = 5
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

    if (o->frame == 0 && o->mode != MODE_BUZZER) {
        explode_at(g, o->x, o->y);
    }

    o->frame++;

    if (o->frame == LAST_BLAST_FRAME) {
        o->kind = KIND_FREE;
    }
}

/* It bursts where it comes down. */
void turn_fire_ball(object_t *o)
{
    o->step_y++;
    o->extra.air.height = (int16_t)(o->extra.air.height - o->step_y);

    if (o->extra.air.height < 0) {
        o->kind = KIND_BLAST;
        o->image = IMAGE_BLAST;
        o->frame = 0;
        o->hp = 3;
        o->mode = MODE_FIGHTING;
    }
}

void turn_moving(object_t *o)
{
    if (o->frame >= 3) {
        o->kind = KIND_FREE;
        return;
    }

    if (o->mode == MODE_BUZZER) {
        o->mode = MODE_DUCH;
    } else {
        o->frame++;
    }

    o->x = (int16_t)(o->x + o->step_x);
    o->y = (int16_t)(o->y + o->step_y);
}

void turn_timed(object_t *o)
{
    o->hp--;

    if (o->hp == 0) {
        o->kind = KIND_FREE;
    }
}

/* ---- arrows ---- */

/* A spy or a ninja often gets away, and one shot in three misses the agile race. The original goes by the shooter's owner,
 * but every missile belongs to the player: so it is the computer's race that counts, for its own shots too (defect 6). */
static bool misses(game_t *g, const object_t *arrow, const object_t *target)
{
    const player_t *shot_at = &g->players[arrow->owner == OWNER_PLAYER ? OWNER_COMPUTER : OWNER_PLAYER];

    if (repair_is_on(g, REPAIR_AGILE_RACE)) {
        shot_at = player_of(g, target);
    }

    return (target->kind == KIND_SPY && game_random(g, 4) > 0) ||
           (target->kind == KIND_NINJA && game_random(g, 6) > 0) ||
           (shot_at->race == RACE_AGILE && game_random(g, 3) == 0);
}

static void hit(object_t *arrow, object_t *target)
{
    damage_object(target, arrow->strength);
    arrow->x = target->x;
    arrow->y = (int16_t)(target->y + 1);
    arrow->image = IMAGE_ARROW;
    arrow->frame = FRAME_HIT;
    arrow->step_x = 0;
    arrow->step_y = 0;
}

/* So that it arrives when its time is over. */
static int step_to(int from, int to, int turns)
{
    return turns != 0 ? (to - from) / turns * 2 : 0;
}

static void steer_arrow(game_t *g, object_t *o)
{
    object_t *target = object_at(g, o->extra.unit.resident);
    bool same_column = abs(o->x - target->x) <= 26, same_row = abs(o->y - target->y) <= 8;

    if (same_column && same_row) {
        if (misses(g, o, target)) {
            o->mode = MODE_BUZZER; /* it flies on */
        } else {
            hit(o, target);
        }
    } else if (same_column) {
        o->x = target->x;
        o->step_x = 0;
        o->step_y = (int16_t)(target->y < o->y ? -8 : 8);
    } else {
        if (same_row) {
            o->y = target->y;
            o->step_y = 0;
        } else {
            o->step_y = (int16_t)step_to(o->y, target->y, o->hp);
        }

        o->step_x = (int16_t)step_to(o->x, target->x, o->hp);
    }
}

/* "resident" is its target, and hp the time that it has left. */
void turn_missile(game_t *g, int number)
{
    object_t *o = object_at(g, number);

    if (o->frame >= FRAME_HIT && o->frame < FRAME_HIT + 2) {
        o->frame++;
        return;
    }

    if (o->frame == FRAME_HIT + 2) {
        o->kind = KIND_FREE;
        return;
    }

    if (object_at(g, o->extra.unit.resident)->kind < FIRST_TARGET) {
        o->mode = MODE_BUZZER;
    }

    if (o->mode != MODE_BUZZER) {
        steer_arrow(g, o);
    }

    o->x = (int16_t)(o->x + o->step_x);
    o->y = (int16_t)(o->y + o->step_y);
    o->hp--;

    if (o->hp == 0) {
        o->kind = KIND_FREE;
    }
}
