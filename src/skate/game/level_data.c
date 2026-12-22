/* level_data.c: where each level starts and what is in it, as lvl_Init's "case Level of" sets them. */
#include "skate/game/level_data.h"

#include "common/random.h"
#include "skate/game/actor.h"

typedef struct point {
    int16_t x, y;
} point_t;

/* lvl_L7Waypoints, SKATE 20f7:0470: numbered from 1, as in the original. */
static const point_t l7_waypoints[8] = {
    {0, 0}, {303, 111}, {159, 191}, {447, 191}, {303, 271}, {159, 351}, {447, 351}, {303, 431},
};

/* act_AppendActor's arguments in its order: Sprite, X, Y, VX, VY, Kind, State, Layer, Vuln, Contact, HP, Count,
 * ObjNo. */
static void append(game_t *g,
                   int sprite,
                   int x,
                   int y,
                   int vx,
                   int vy,
                   uint8_t kind,
                   uint8_t state,
                   uint8_t layer,
                   uint8_t vuln,
                   uint8_t contact,
                   int16_t hp,
                   uint8_t count,
                   uint8_t object)
{
    actor_model_t model;

    model.sprite = (int16_t)sprite;
    model.x = (int16_t)x;
    model.y = (int16_t)y;
    model.vx = (int16_t)vx;
    model.vy = (int16_t)vy;
    model.kind = kind;
    model.state = state;
    model.layer = layer;
    model.vulnerability = vuln;
    model.contact = contact;
    actor_append(g, &model, hp, count, object);
}

static actor_t *top(game_t *g)
{
    return &g->actors[g->actor_top];
}

static void set_aux(game_t *g, int16_t aux1, int16_t aux2)
{
    top(g)->aux1 = aux1;
    top(g)->aux2 = aux2;
}

/* The same in every level after ply_X and ply_Y. */
static void start_player(game_t *g, int16_t x, int16_t y)
{
    g->player.x = x;
    g->player.y = y;
    g->player.pose = 8;
    g->player.y2 = g->player.y;
    g->player.state = PS_AIR_RIGHT;
    g->player.vy = 0;
    g->player.vx = 8;
    g->player.facing = 8;
}

/* lvl_PlaceBossBlockL4, SKATE 1000:2302 */
static void place_boss_block_l4(game_t *g)
{
    const int h = g->map.height;

    g->map.cells[269 * h + 32] = 0xA8;
    g->map.cells[270 * h + 32] = 0xAA;
    g->map.cells[269 * h + 33] = 0xAC;
    g->map.cells[270 * h + 33] = 0xAE;
}

/* lvl_BumpFieldL5, SKATE 1000:22d7 */
static void bump_field_l5(game_t *g)
{
    for (int i = 141; i <= 156; i++) {
        g->map.cells[i * g->map.height + 43]++;
    }
}

/* lvl_Init, level 0 */
static void place_level0(game_t *g)
{
    colors_set_background(&g->colors, 15, 15, 63);
    start_player(g, 280, 255);

    if (g->detail > 0) {
        append(g, 0x7E, 350, 208, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
        set_aux(g, 3, 2);
        append(g, 0x81, 200, 178, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
        set_aux(g, 4, 2);
        append(g, 0x7D, 300, 120, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
        set_aux(g, 3, 3);

        if (g->detail == 2) {
            append(g, 0x7D, 100, 100, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
            set_aux(g, 3, 3);
            append(g, 0x7D, 400, 80, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
            set_aux(g, 3, 3);
            append(g, 0x7D, 200, 150, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
            set_aux(g, 3, 3);
            append(g, 0x7D, 530, 200, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
            set_aux(g, 3, 3);
            append(g, 0x81, 250, 200, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
            set_aux(g, 4, 2);
        }

        append(g, 0x80, 90, 60, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
        set_aux(g, 600, 16);
        append(g, 0x80, 80, 75, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
        set_aux(g, 400, 16);
        append(g, 0x80, 120, 90, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
        set_aux(g, 200, 16);
        append(g, 0x7F, 100, 58, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
        set_aux(g, 1000, 20);
    }
}

/* lvl_Init, level 1 */
static void place_level1(game_t *g, uint8_t from_level)
{
    colors_set_background(&g->colors, 15, 15, 63);

    if (from_level == 0) {
        start_player(g, 104, 295);
    } else {
        start_player(g, 2712, 20);
    }

    append(g, 0x87, 192, 260, 0, 0, KIND_PATROLLER, 0, 3, 0, 0, 0, 0, 0);
    actor_set_range(top(g), 100, 200);

    if (!g->object_flags[3]) {
        append(g, 0x89, 2706, 84, 0, 0, KIND_STATIC, 0, 2, 0, 6, 0, 0, 0);
        g->exit_open = true;
    }

    if (g->detail > 0) {
        append(g, 0x82, 416, 224, 0, 0, KIND_STATIC, 0, 2, 0, TER_GROUND, 0, 0, 0);
        append(g, 0x7D, 100, 98, -1, 0, KIND_WRAPPER, 0, 1, 0, 0, 0, 0, 0);
        set_aux(g, 3, 4);
        actor_set_range(top(g), -20, 500);
        append(g, 0x7F, 680, 220, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
        set_aux(g, 3, 2);
        append(g, 0x81, 1000, 244, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
        set_aux(g, 3, 2);
        append(g, 0x82, 50, 256, 0, 0, KIND_STATIC, 0, 2, 1, TER_GROUND, 0, 0, 0);

        if (g->detail == 2) {
            append(g, 0x7E, 400, 130, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
            set_aux(g, 3, 3);
        }
    }

    append(g, ITEM_KEY_L1, 1060, 110, 0, 0, KIND_BOUNCER, 0, 2, 0, CT_ITEM, 0, 1, 5);
    append(g, 0x5C, 1860, 90, 0, 16, KIND_BOUNCER, 0, 2, 0, CT_WEAPON, 0, 1, 6);
    append(g, 0x50, 1384, 140, 0, 16, KIND_STATIC, 0, 3, 0, CT_PROTECTOR, 4, 1, 7);

    if (g->object_flags[7]) {
        top(g)->value = HIT_HURT;
    }

    append(g, 0x51, 420, 20, 0, 16, KIND_STATIC, 0, 3, 0, CT_PROTECTOR, 1, 1, 4);

    if (g->object_flags[4]) {
        top(g)->value = HIT_KILL;
    }

    append(g, 0x77, 1200, 140, 0, 16, KIND_STATIC, 0, 2, 0, CT_ENERGY, 0, 1, 8);
}

/* lvl_Init, level 2 */
static void place_level2(game_t *g, uint8_t from_level)
{
    colors_set_background(&g->colors, 7, 7, 32);

    if (from_level > 2) {
        start_player(g, 776, 207);
    } else {
        start_player(g, 96, 142);
    }

    append(g, 0x7F, 768, 127, 0, 0, KIND_STATIC, 0, 2, 0, 0, 0, 4, 0);

    if (!g->object_flags[9]) {
        top(g)->frame = 3;
        g->exit_open = true;
    }

    append(g, 0x7D, 64, 16, 0, 0, KIND_STATIC, 0, 2, 0, 0, 0, 0, 2);
    append(g, 0x83, 512, 207, 0, 0, KIND_ARENA_JUMPER, 6, 2, 0, CT_HURT, 40, 0, 10);
    append(g, 0x79, 440, 303, 0, 16, KIND_STATIC, 0, 2, 0, CT_ENERGY, 0, 1, 11);
}

/* lvl_Init, level 3 */
static void place_level3(game_t *g, uint8_t from_level)
{
    colors_set_background(&g->colors, 0, 0, 0);

    if (from_level > 3) {
        start_player(g, 1540, 335);
    } else {
        start_player(g, 848, 783);
    }

    append(g, 0x7D, 1016, 284, 8, 0, KIND_STATIC, 2, 3, 0, CT_KILL, 0, 0, 13);

    if (!g->object_flags[14]) {
        top(g)->kind = KIND_ROLLER_2;
    }

    append(g, 0x8F, 1460, 272, 0, 0, KIND_BREAKABLE, 0, 3, 1, TER_WALL, 0, 0, 13);

    if (!g->object_flags[14]) {
        g->map.cells[72 * 100 + 16]--; /* a literal 100, not the map's height */
    }

    append(g, 0x7E, 1062, 270, 8, 0, KIND_STATIC, 2, 3, 0, CT_KILL, 0, 0, 14);
    append(g, ITEM_KEY_L3, 1396, 1160, 0, 0, KIND_BOUNCER, 0, 2, 0, CT_ITEM, 0, 1, 12);
    append(g, 0x88, 1192, 991, 0, 0, KIND_AMBUSHER, 0, 3, 2, CT_HURT_ONCE, 4, 0, 0);
    append(g, 0x88, 1208, 1353, 0, 0, KIND_AMBUSHER, 0, 3, 2, CT_HURT_ONCE, 4, 0, 0);
    append(g, 0x88, 1448, 1119, 0, 0, KIND_AMBUSHER, 0, 3, 2, CT_HURT_ONCE, 4, 0, 0);
    append(g, 0x88, 568, 1407, 0, 0, KIND_AMBUSHER, 0, 3, 2, CT_HURT_ONCE, 4, 0, 0);
    append(g, 0x88, 280, 831, 0, 0, KIND_AMBUSHER, 0, 3, 2, CT_HURT_ONCE, 4, 0, 0);
    append(g, 0x66, 212, 1551, 0, 0, KIND_BOUNCER, 0, 3, 0, CT_WEAPON, 0, 0, 15);
    append(g, ITEM_BLAST_8, 192, 1167, 0, 16, KIND_STATIC, 0, 2, 0, CT_ITEM, 0, 1, 16);
    append(g, 0x77, 1192, 351, 0, 16, KIND_STATIC, 0, 2, 0, CT_ENERGY, 0, 1, 17);
    append(g, 0x79, 48, 656, 0, 16, KIND_STATIC, 0, 2, 0, CT_ENERGY, 0, 1, 18);
}

/* lvl_Init, level 4 */
static void place_level4(game_t *g)
{
    colors_set_background(&g->colors, 0, 48, 63);
    start_player(g, 104, 463);

    append(g, 0x8B, 4320, 539, 0, 0, KIND_BOSS, 6, 0, 0, 0, 0, 0, 19);
    append(g, 0x8B, 4288, 540, 0, 0, KIND_BOSS, 0, 0, 0, 0, 0, 0, 19);
    append(g, 0x8B, 4288, 540, 0, 0, KIND_BOSS, 0, 0, 0, CT_KILL, 80, 0, 19);

    if (!g->object_flags[19]) {
        place_boss_block_l4(g);
    }

    append(g, 0x7D, 560, 462, 0, 0, KIND_STATIC, 0, 3, 0, 0, 0, 0, 0);
    append(g, 0x7E, 620, 462, 0, 0, KIND_STATIC, 0, 3, 0, 0, 0, 0, 0);
    append(g, 0x7D, 680, 462, 0, 0, KIND_STATIC, 0, 3, 0, 0, 0, 0, 0);
    append(g, 0x7F, 200, 496, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
    set_aux(g, 3, 2);
    append(g, 0x80, 300, 496, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
    set_aux(g, 3, 2);
    append(g, 0x83, 200, 200, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
    set_aux(g, 15, 5);
    append(g, 0x83, 350, 250, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
    set_aux(g, 15, 5);
    append(g, 0x82, 90, 160, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
    set_aux(g, 600, 8);
    append(g, 0x82, 80, 175, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
    set_aux(g, 400, 8);
    append(g, 0x82, 120, 190, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
    set_aux(g, 200, 8);
    append(g, 0x81, 100, 150, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
    set_aux(g, 1000, 10);
    append(g, 0x97, 1088, 415, 0, 0, KIND_TURRET, 0, 3, 2, CT_HURT_ONCE, 2, 0, 0);
    top(g)->direction = -1;
    append(g, 0x97, 3456, 255, 0, 0, KIND_TURRET, 0, 3, 2, CT_HURT_ONCE, 2, 0, 0);
    top(g)->direction = -1;
    append(g, 0x97, 3536, 351, 0, 0, KIND_TURRET, 0, 3, 2, CT_HURT_ONCE, 2, 0, 0);
    top(g)->direction = -1;
    append(g, 0x97, 3584, 415, 0, 0, KIND_TURRET, 0, 3, 2, CT_HURT_ONCE, 2, 0, 0);
    top(g)->direction = -1;
    append(g, ITEM_BLAST_7, 3450, 400, 0, 16, KIND_STATIC, 0, 2, 0, CT_ITEM, 0, 1, 20);
    append(g, ITEM_BLAST_8, 2664, 111, 0, 16, KIND_STATIC, 0, 2, 0, CT_ITEM, 0, 1, 21);
    append(g, 0x51, 600, 287, 0, 16, KIND_STATIC, 0, 3, 0, CT_PROTECTOR, 1, 1, 22);

    if (g->object_flags[22]) {
        top(g)->value = HIT_KILL;
    }

    append(g, 0x78, 1032, 320, 0, 16, KIND_STATIC, 0, 2, 0, CT_ENERGY, 0, 1, 23);
    append(g, 0x78, 3984, 144, 0, 16, KIND_STATIC, 0, 2, 0, CT_ENERGY, 0, 1, 24);
}

/* lvl_Init, level 5 */
static void place_level5(game_t *g)
{
    colors_set_background(&g->colors, 0, 0, 63);
    start_player(g, 80, 16);

    append(g, 0x8C, 2512, 703, 0, 0, KIND_CHARGER, 6, 3, 0, CT_HURT, 160, 0, 25);
    append(g, 0x82, 2496, 703, 0, 0, KIND_STATIC, 2, 0, 0, CT_KILL, 0, 0, 0);

    if (!g->object_flags[28]) {
        top(g)->contact = 0;
        bump_field_l5(g);
    }

    append(g, 0x7D, 801, 268, 0, 0, KIND_TURRET_UP, 2, 3, 2, CT_HURT_ONCE, 2, 0, 0);
    append(g, 0x7D, 353, 268, 0, 0, KIND_TURRET_UP, 2, 3, 2, CT_HURT_ONCE, 2, 0, 0);
    append(g, 0x7D, 1968, 908, 0, 0, KIND_TURRET_UP, 2, 3, 2, CT_HURT_ONCE, 2, 0, 0);
    append(g, 0x7D, 2032, 684, 0, 0, KIND_TURRET_UP, 2, 3, 2, CT_HURT_ONCE, 2, 0, 0);
    append(g, ITEM_KEY_L5, 2082, 954, 0, 0, KIND_BOUNCER, 0, 3, 0, CT_ITEM, 0, 2, 26);
    append(g, 0x78, 1296, 352, 0, 0, KIND_BOUNCER, 0, 3, 0, CT_ENERGY, 0, 0, 27);
    append(g, 0x60, 224, 100, 0, 0, KIND_BOUNCER, 0, 3, 0, CT_WEAPON, 0, 0, 29);
    append(g, ITEM_BLAST_7, 48, 527, 0, 16, KIND_STATIC, 0, 2, 0, CT_ITEM, 0, 1, 30);
    append(g, 0x78, 880, 740, 0, 0, KIND_BOUNCER, 0, 3, 0, CT_ENERGY, 0, 0, 31);
    append(g, 0x7A, 660, 740, 0, 0, KIND_BOUNCER, 0, 3, 0, CT_ENERGY, 0, 0, 32);
    append(g, 0x50, 1424, 719, 0, 16, KIND_STATIC, 0, 3, 0, CT_PROTECTOR, 4, 1, 33);

    if (g->object_flags[33]) {
        top(g)->value = HIT_HURT;
    }

    if (g->detail > 0) {
        append(g, 0x91, 546, 880, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
        set_aux(g, 4, 2);

        if (g->detail == 2) {
            append(g, 0x91, 596, 900, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
            set_aux(g, 4, 2);
        }
    }
}

/* lvl_Init, level 6 */
static void place_level6(game_t *g)
{
    colors_set_background(&g->colors, 0, 32, 63);
    start_player(g, 32, 2015);

    if (g->detail > 0) {
        append(g, 0x8D, 378, 1213, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
        set_aux(g, 3, 3);
        append(g, 0x8C, 440, 186, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
        set_aux(g, 4, 3);
        append(g, 0x8B, 193, 973, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
        set_aux(g, 6, 3);

        if (g->detail == 2) {
            append(g, 0x8D, 82, 1332, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
            set_aux(g, 3, 3);
            append(g, 0x8D, 729, 1318, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
            set_aux(g, 3, 3);
            append(g, 0x8C, 160, 866, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
            set_aux(g, 4, 3);
            append(g, 0x8C, 299, 1203, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
            set_aux(g, 4, 3);
            append(g, 0x8B, 80, 1203, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
            set_aux(g, 6, 3);
            append(g, 0x8B, 326, 176, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
            set_aux(g, 6, 3);
        }
    }

    append(g, 0x6E, 1160, 1190, 0, 0, KIND_BOUNCER, 0, 3, 0, CT_WEAPON, 0, 0, 34);
    append(g, 0x7A, 720, 1640, 0, 0, KIND_BOUNCER, 0, 3, 0, CT_ENERGY, 0, 0, 35);
    append(g, 0x77, 1136, 1050, 0, 0, KIND_BOUNCER, 0, 3, 0, CT_ENERGY, 0, 0, 37);
    append(g, ITEM_BLAST_7, 528, 1183, 0, 0, KIND_BOUNCER, 0, 3, 0, CT_ITEM, 0, 0, 39);
    append(g, ITEM_BLAST_7, 144, 600, 0, 0, KIND_BOUNCER, 0, 3, 0, CT_ITEM, 0, 0, 40);
    append(g, 0x50, 320, 1180, 0, 16, KIND_STATIC, 0, 3, 0, CT_PROTECTOR, 4, 1, 41);

    if (g->object_flags[41]) {
        top(g)->value = HIT_HURT;
    }
}

/* lvl_Init, level 7 */
static void place_level7(game_t *g)
{
    const point_t *const center = &l7_waypoints[4];
    const int stars = g->detail * 10 + 10;

    colors_set_background(&g->colors, 0, 0, 0);
    for (int i = 1; i <= 3; i++) { /* FillChar(lvl_CycleRGB, 6, 0) */
        g->cycle_rgb[i] = 0;
    }

    g->cycle_rgb[1] = 0;
    g->cycle_rgb[2] = 0;
    g->cycle_rgb[3] = 63;
    g->cycle_channel = 3;
    start_player(g, 152, 319);

    append(g, 0x87, center->x, center->y, 8, 8, KIND_FINAL_FLYER, 0, 2, 2, CT_HURT, 200, 0, 0);
    append(g, 0x82, center->x, center->y, 0, 0, KIND_CYCLER, 1, 2, 0, CT_HURT, 0, 0, 0);
    top(g)->value = 4;
    top(g)->aux1 = top(g)->x;
    top(g)->aux2 = top(g)->y;
    append(g, 0x7F, 300, 80, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
    set_aux(g, 5, 5);
    append(g, 0x80, 60, 140, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
    set_aux(g, 15, 15);
    append(g, 0x7F, 220, 180, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
    set_aux(g, 5, 5);
    append(g, 0x81, 80, 90, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
    set_aux(g, 200, 200);

    for (int i = 1; i <= stars; i++) {
        /* Turbo Pascal evaluates the arguments from left to right */
        const int dim = random_below(&g->random_seed, 5) == 0;
        const int x = random_below(&g->random_seed, 330);
        const int y = random_below(&g->random_seed, 200);

        append(g, 0x7E - dim, x, y, 0, 0, KIND_STATIC, 0, 1, 0, 0, 0, 0, 0);
        set_aux(g, 200, 200);
    }
}

void level_data_place(game_t *g, uint8_t from_level, uint8_t level)
{
    switch (level) {
    case 0:
        place_level0(g);
        break;
    case 1:
        place_level1(g, from_level);
        break;
    case 2:
        place_level2(g, from_level);
        break;
    case 3:
        place_level3(g, from_level);
        break;
    case 4:
        place_level4(g);
        break;
    case 5:
        place_level5(g);
        break;
    case 6:
        place_level6(g);
        break;
    case 7:
        place_level7(g);
        break;
    default:
        break;
    }
}
