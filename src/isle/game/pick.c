#include "isle/game/pick.h"

#include <string.h>

#include "isle/game/find.h"
#include "isle/game/modes.h"
#include "isle/game/motion.h"
#include "isle/game/pointer.h"

pick_t pick_place(int x, int y)
{
    pick_t pick;

    memset(&pick, 0, sizeof pick);
    pick.x = (int16_t)x;
    pick.y = (int16_t)y;
    return pick;
}

void pick_take(game_t *g)
{
    const view_t *view = motion_shown(g);
    int number;

    if (!modes_is_improved(g) || view == NULL) {
        return;
    }

    map_place_t place = pointer_shown(g, motion_dragon(g));
    pick_t pick = pick_place(place.x, place.y);

    pick.from_picture = true;

    while (pick.count < MAX_PICKED &&
           (number = find_among(g, view->objects, view->count, place.x, place.y, pick.count + 1)) != 0) {
        pick.hits[pick.count].number = (int16_t)number;
        pick.hits[pick.count].serial = view->serials[number];
        pick.count++;
    }

    g->pick = pick;
}

pick_t pick_use(game_t *g)
{
    pick_t pick = g->pick;

    g->pick.from_picture = false;
    return pick.from_picture && modes_is_improved(g) ? pick : pick_place(g->pointer_x, g->pointer_y);
}

int pick_nth(const game_t *g, const pick_t *pick, int nth)
{
    if (!pick->from_picture) {
        return find_at_point(g, pick->x, pick->y, nth);
    }

    for (int i = 0; i < pick->count; i++) {
        int number = pick->hits[i].number;

        if (g->serials[number] != pick->hits[i].serial || !find_can_be_seen(&g->objects[number])) {
            continue;
        }

        if (nth == 1) {
            return number;
        }

        nth--;
    }

    return 0;
}
