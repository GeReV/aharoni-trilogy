#include "skate/game/ahead.h"

#include <setjmp.h>
#include <string.h>

#include "host/host.h"
#include "skate/game/level.h"

static jmp_buf way_out;

void ahead_leave(const game_t *g)
{
    if (g->ahead) {
        longjmp(way_out, 1);
    }
}

const picture_t *ahead_picture(const game_t *g)
{
    static game_t copy; /* too large for a DOS stack */

    if (!g->in_level) {
        return NULL;
    }

    host_lock_sound(); /* or the driver would change it meanwhile */
    copy = *g;
    host_unlock_sound();
    copy.ahead = true;
    copy.in_level = false;
    copy.sound.write = NULL; /* its sound still runs, for the random numbers it takes */
    memset(&copy.hooks, 0, sizeof copy.hooks);

    if (setjmp(way_out) != 0) {
        return NULL;
    }

    if (level_finish_update(&copy)) {
        return NULL;
    }

    level_begin_update(&copy);
    return picture_finished(&copy.pictures, 0);
}
