/* repairs.h: rules of the original that do not do what they were meant to do, and that the improved game repairs.
 *
 * A repair is another answer at the place where its rule is applied, so it can be switched on and off at any time: F5, or
 * --no-fixes. What was decided before stays. */
#ifndef ISLE_GAME_REPAIRS_H
#define ISLE_GAME_REPAIRS_H

#include "isle/game/game.h"

typedef enum repair {
    REPAIR_DIFFICULTY,
    REPAIR_BEST_SCORE,
    REPAIR_FIGHT_BONUS,
    REPAIR_LAST_MENU,
    REPAIR_AGILE_RACE,
    REPAIR_OIL_REPORT,
    REPAIR_LONG_BOW,
    REPAIR_LOST_RAM,
    REPAIR_SPEAKER_TUNES,
    REPAIR_TURN_COUNT,
    REPAIR_LATE_YEARS,
    REPAIR_FOUNTAIN_LAND,
    REPAIR_SKIN_COLORS,
    REPAIR_MONEY_MESSAGE,
    REPAIR_NEXT_BY_SPACE,
    REPAIR_COUNT
} repair_t;

typedef struct repair_info {
    int defect; /* its number in section 14 of the reconstruction's docs/PROGRAM.md */
    const char *name;
} repair_info_t;

extern const repair_info_t repairs[REPAIR_COUNT];

/* Never in the original game. */
bool repair_is_on(const game_t *g, repair_t repair);

#endif
