#include "isle/game/repairs.h"

#include <assert.h>

#include "isle/game/modes.h"

const repair_info_t repairs[REPAIR_COUNT] = {
    [REPAIR_DIFFICULTY] = {1, "the difficulty chosen counts"},
    [REPAIR_BEST_SCORE] = {3, "the best score of all is kept"},
    [REPAIR_LAST_MENU] = {5, "the first race can build on island 9"},
    [REPAIR_AGILE_RACE] = {6, "the third race is protected on both sides"},
    [REPAIR_LONG_BOW] = {8, "Long Bows keep their strength"},
};

bool repair_is_on(const game_t *g, repair_t repair)
{
    assert(repair >= 0 && repair < REPAIR_COUNT);
    (void)repair;
    return modes_has_repairs(g);
}
