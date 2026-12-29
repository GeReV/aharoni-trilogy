#include "isle/game/tables.h"

#include "isle/game/game.h"

/* CropCell, ISLE 2690:002c */
const uint8_t crop_cells[CROP_COUNT] = {204, 209, 214};

/* CoinCol, ISLE 2690:0030 */
const int8_t coin_columns[COIN_PILES] = {0, 2, 1, -2, -1, 4, 3, 5};

/* CoinRow, ISLE 2690:0040 */
const int8_t coin_rows[COIN_PILES] = {0, 0, 1, 0, 1, 0, 1, 2};

/* MenuSize, ISLE 2690:0050, and the 0 behind it */
const uint8_t menu_sizes[MENU_LEVELS] = {4, 6, 7, 9, 10, 10, 11, 11, 11, 0};

/* MenuKinds, ISLE 2690:005a */
const uint8_t menu_kinds[MENU_KINDS] = {KIND_HOME,    KIND_KNIGHTS,   KIND_ARCHERS,   KIND_TOWER,
                                        KIND_STABLES, KIND_WIND_MILL, KIND_MONASTERY, KIND_SECRET,
                                        KIND_TEMPLE,  KIND_CASTLE,    KIND_STATUE};

/* DirectionOf, ISLE 2690:0070 */
const uint8_t directions[3][3] = {{3, 4, 5}, {2, 0, 6}, {1, 0, 7}};

/* StarColours, ISLE 2690:007a */
const uint8_t star_colors[STAR_COLORS] = {217, 160, 124};

/* scr_TitleWave, ISLE 2690:007e */
const int8_t wave_heights[WAVE_LENGTH] = {3, 2, 0, -2, -3, -2, 0, 2};

/* eng_TrailStep, ISLE 2690:015e */
const int8_t trail_steps[TRAIL_LENGTH] = {3, 2, 0, -2, -3, -2, 0, 2};

/* BobTab, ISLE 2690:027c */
const int8_t bob_heights[BOB_LENGTH] = {0, 0, 1, 2, 2, 3, 3, 3, 3, 2, 2, 1, 0, 0, -1, -1, -1, -1};

/* RiseTab, ISLE 2690:028e */
const int8_t rise_heights[RISE_LENGTH] = {2, 12, 19, 25, 30, 34, 37, 39, 40};

/* DebrisTab, ISLE 2690:0174. The second number of each is not used. */
const int16_t debris[DEBRIS_KINDS][2] = {{93, 5}, {93, 5}, {93, 7}, {93, 7},  {99, 7}, {101, 7},
                                         {95, 7}, {99, 9}, {97, 9}, {103, 9}, {95, 7}, {95, 7}};

const uint8_t order_keys[ORDER_KEYS] = {SC_B, SC_W, SC_A, SC_D, SC_F, SC_G};

/* What follows is by kind. Trainer, ISLE 2690:016c: from KIND_MONK on */
static const uint8_t trainers[] = {KIND_MONASTERY, KIND_KNIGHTS, KIND_STABLES, KIND_ARCHERS,
                                   KIND_SECRET,    KIND_STABLES, KIND_KNIGHTS, KIND_SECRET};

/* UnitPic, ISLE 2690:01ae: from KIND_PEASANT on */
static const int16_t unit_pictures[] = {118, 148, 159, 209, 175, 241, 257, 273, 225, 85, 38, 46,
                                        50,  54,  72,  58,  80,  76,  68,  287, 287, 62, 62, 192};

/* BuildTime, ISLE 2690:01de: from KIND_HOME on */
static const uint8_t build_times[] = {10, 20, 10, 10, 10, 10, 20, 30, 30, 30};

/* HitPointsOf, ISLE 2690:0218: from KIND_PEASANT on */
static const int16_t hit_points[] = {30,  10,  40,  60,  40, 60,  140, 140, 50, 50,  120, 160,
                                     160, 160, 160, 160, 80, 120, 120, 15,  15, 240, 300};

/* Price, ISLE 2690:0246: from KIND_MONK on */
static const uint8_t prices[] = {80,  40,  60, 40,  120, 120, 60, 80, 14,  200, 40, 40,
                                 100, 100, 80, 160, 200, 120, 0,  0,  100, 140, 120};

/* Upkeep, ISLE 2690:025e: from KIND_HOME on */
static const uint8_t upkeeps[] = {2, 4, 4, 4, 4, 4, 0, 0, 4, 4, 0, 0};

/* StrengthOf, ISLE 2690:026a: from KIND_PEASANT on */
static const uint8_t strengths[2][KIND_SPY - KIND_PEASANT + 1] = {{0, 0, 3, 4, 2, 5, 10, 25, 3},
                                                                  {0, 2, 5, 7, 3, 8, 17, 40, 5}};

/* 0 for a kind that the table does not have. */
#define LOOK_UP(table, first, kind) \
    ((kind) >= (first) && (kind) < (first) + (int)(sizeof(table) / sizeof(table)[0]) ? (table)[(kind) - (first)] : 0)

int trainer_of(int kind)
{
    return LOOK_UP(trainers, KIND_MONK, kind);
}

int picture_of(int kind)
{
    return LOOK_UP(unit_pictures, KIND_PEASANT, kind);
}

int build_time_of(int kind)
{
    return LOOK_UP(build_times, KIND_HOME, kind);
}

int hit_points_of(int kind)
{
    return LOOK_UP(hit_points, KIND_PEASANT, kind);
}

int price_of(int kind)
{
    return LOOK_UP(prices, KIND_MONK, kind);
}

int upkeep_of(int kind)
{
    return LOOK_UP(upkeeps, KIND_HOME, kind);
}

int least_strength_of(int kind)
{
    return LOOK_UP(strengths[0], KIND_PEASANT, kind);
}

int best_strength_of(int kind)
{
    return LOOK_UP(strengths[1], KIND_PEASANT, kind);
}
