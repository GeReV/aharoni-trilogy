#include "isle/game/ahead.h"

#include <setjmp.h>
#include <string.h>

#include "isle/game/turn.h"

static jmp_buf way_out;

void ahead_leave(const game_t *g)
{
    if (g->ahead) {
        longjmp(way_out, 1);
    }
}

bool ahead_view(const game_t *g, view_t *next)
{
    static game_t copy; /* too large for a DOS stack */

    copy = *g;
    copy.ahead = true;
    copy.hooks.step = NULL;
    copy.hooks.call = NULL;
    copy.hooks.before_input = NULL;

    if (setjmp(way_out) != 0) {
        return false;
    }

    turn_finish(&copy);

    if (copy.island_result != RESULT_NONE) {
        return false;
    }

    turn_begin(&copy);
    view_record(&copy, next);
    return true;
}
