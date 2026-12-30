#include "isle/game/repairs.h"

#include <assert.h>

#include "isle/game/modes.h"

const repair_info_t repairs[REPAIR_COUNT] = {
    [REPAIR_DIFFICULTY] = {1, "the difficulty chosen counts"},
    [REPAIR_BEST_SCORE] = {3, "the best score of all is kept"},
    [REPAIR_FIGHT_BONUS] = {4, "the bonus for swordplay does not overflow"},
    [REPAIR_LAST_MENU] = {5, "the first race can build on island 9"},
    [REPAIR_AGILE_RACE] = {6, "the third race is protected on both sides"},
    [REPAIR_OIL_REPORT] = {7, "the report counts the oil"},
    [REPAIR_LONG_BOW] = {8, "Long Bows keep their strength"},
    [REPAIR_LOST_RAM] = {9, "a ram leaves a ruined tower"},
    [REPAIR_SPEAKER_TUNES] = {11, "the speaker's tunes play from the start"},
    [REPAIR_TURN_COUNT] = {13, "an island can last for ever"},
    [REPAIR_LATE_YEARS] = {14, "after 400 years the computer builds no more, also in a loaded game"},
    [REPAIR_FOUNTAIN_LAND] = {15, "loading closes no land around fountains"},
    [REPAIR_SKIN_COLORS] = {16, "a loaded game has its own skin colours"},
    [REPAIR_MONEY_MESSAGE] = {18, "only the player's lack of money is told"},
    [REPAIR_NEXT_BY_SPACE] = {24, "Space goes on in windows without buttons"},
};

bool repair_is_on(const game_t *g, repair_t repair)
{
    assert(repair >= 0 && repair < REPAIR_COUNT);
    (void)repair;
    return modes_has_repairs(g);
}
