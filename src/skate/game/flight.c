#include "skate/game/flight.h"

#include <string.h>

#include "skate/game/actor.h"
#include "skate/game/scene.h"

enum {
    FLYER = 0xA3,
    POSE_HELD = 0x2B,
    RELEASE_X = 3000,
    FALLEN_Y = 254
};

void flight_pick_up(game_t *g)
{
    const actor_model_t flyer = actor_model(FLYER, 4320, 385, 0, 0, KIND_STATIC, 0, 2, 0, 0);
    bool carried = false;

    sound_play_song(&g->sound, 0, 1, true);
    /* With no slot free the original goes on with slot -1, before the actor array; here the flyer does not come. Slots
     * 31 to 150 are never all taken on level 4's way out. */
    if (!actor_spawn(g, &flyer)) {
        return;
    }
    actor_t *a = &g->actors[g->last_slot];
    g->weapon_cooldown = 0;
    do {
        scene_render_and_show(g);
        a->frame = (int16_t)((a->frame + 1) % 4);
        a->x = (int16_t)(a->x + 8);
        if (carried) {
            a->y = (int16_t)(a->y - 16);
            g->player.x = (int16_t)(g->player.x + 8);
            g->player.y = (int16_t)(g->player.y - 16);
            g->player.y2 = (int16_t)(g->player.y2 - 16);
        } else if (a->x >= g->player.x) {
            g->player.x = (int16_t)(a->x + 16);
            carried = true;
            g->player.pose = POSE_HELD;
            g->player.y = (int16_t)(g->player.y - 62);
            g->origin_y -= 62; /* held by the hands now: no motion */
            g->player.y2 = (int16_t)(g->player.y2 - 62);
        }
    } while (a->x <= g->map.width * 16);
}

/* A cloud of 3 by 2 tiles, from tile 0x96, with its top left at (col, row). scn_Place3x2Tiles, SKATE 1000:5f81 */
static void place_cloud(game_t *g, int col, int row)
{
    for (int i = col; i <= col + 2; i++) {
        g->map.cells[i * g->map.height + row] = (uint8_t)(i + 0x96 - col);
        g->map.cells[i * g->map.height + row + 1] = (uint8_t)(i + 0x99 - col);
    }
}

typedef struct flight_actor {
    int16_t sprite, x, y, aux1, aux2;
} flight_actor_t;

/* The flyer, the birds and the clouds' companions, and what each keeps in aux1 and aux2. */
static const flight_actor_t flight_actors[] = {
    {0x82, 90, 60, 600, 8},  {0x82, 80, 75, 400, 8}, {0x82, 120, 90, 200, 8}, {0x81, 100, 80, 1000, 10},
    {0x83, 400, 150, 13, 5}, {0x83, 150, 60, 14, 5}, {0x83, 250, 170, 15, 5}, {0x83, 350, 120, 12, 5},
    {0x83, 500, 130, 15, 5}, {0x83, 550, 50, 15, 5}};

static const uint8_t clouds[][2] = {{31, 10}, {50, 4},  {90, 7},   {125, 9}, {145, 3}, {180, 5}, {42, 2},
                                    {70, 8},  {115, 5}, {132, 10}, {170, 6}, {200, 3}, {42, 8},  {145, 6},
                                    {75, 5},  {192, 7}, {112, 7},  {212, 9}, {150, 3}, {190, 4}};

void flight_to_level5(game_t *g)
{
    const actor_model_t flyer = actor_model(FLYER, 100, 100, 0, 0, KIND_STATIC, 0, 2, 0, 0);
    bool released = false;

    memset(g->map.cells, 0, sizeof g->map.cells);
    g->weapon_cooldown = 0;
    g->scr_x = 0;
    g->scr_y = 0;
    g->actor_top = 30;
    actor_append(g, &flyer, 0, 0, 0);
    for (size_t i = 0; i < sizeof flight_actors / sizeof flight_actors[0]; i++) {
        const flight_actor_t *f = &flight_actors[i];
        const actor_model_t m = actor_model(f->sprite, f->x, f->y, 0, 0, KIND_STATIC, 0, 1, 0, 0);
        actor_append(g, &m, 0, 0, 0);
        g->actors[g->actor_top].aux1 = f->aux1;
        g->actors[g->actor_top].aux2 = f->aux2;
    }
    for (size_t i = 0; i < sizeof clouds / sizeof clouds[0]; i++) {
        place_cloud(g, clouds[i][0], clouds[i][1]);
    }
    g->player.pose = POSE_HELD;
    g->player.x = 116;
    g->player.y = 100;
    g->player.y2 = 100;
    picture_reset(&g->pictures);
    do {
        actor_t *a = &g->actors[31];
        scene_render_and_show(g);
        g->player.x = (int16_t)(g->player.x + 16);
        g->scr_x = (int16_t)(g->scr_x + 2);
        a->x = (int16_t)(a->x + 16);
        a->frame = (int16_t)((a->frame + 1) % 4);
        if (released) {
            g->player.y = (int16_t)(g->player.y + g->player.vy);
            g->player.vy = (int16_t)(g->player.vy + 2);
            a->y = (int16_t)(a->y - 8);
        } else if (g->player.x > RELEASE_X) {
            released = true;
            g->player.vy = 2;
            g->player.pose = 0;
            g->player.y = (int16_t)(g->player.y + 62);
            g->origin_y += 62;
            g->player.y2 = (int16_t)(g->player.y2 + 62);
        }
    } while (g->player.y <= FALLEN_Y);
}
