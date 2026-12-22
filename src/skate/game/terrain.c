#include "skate/game/terrain.h"

#include <stdlib.h>

#include "skate/game/actor.h"

/* ter_GetTerrainAt, SKATE 1000:07c1 */
terrain_t terrain_at(const game_t *g, int x, int y)
{
    terrain_t t = {0, 0};
    int column = x / 16;
    int row = y / 16;
    if (x < 0 || row < 0 || column >= g->map.width || row >= g->map.height) {
        return t;
    }
    uint8_t half = g->tile_attributes[g->map.cells[column * g->map.height + row]].half[(x / 8) % 2];
    t.height = half & 0x0F;
    t.kind = half & 0xF0;
    return t;
}

/* ter_CanStepAcross, SKATE 1000:086f */
bool terrain_can_step(const game_t *g, int x1, int x2, int y)
{
    int top = 15 - y % 16;
    terrain_t from = terrain_at(g, x1, y);
    if ((from.kind & TER_GROUND) == 0 || from.height >= top) {
        from = terrain_at(g, x1, y + 16);
        from.height -= 16;
    }
    if ((from.kind & TER_GROUND) == 0) {
        return true;
    }
    terrain_t to = terrain_at(g, x2, y);
    if ((to.kind & TER_GROUND) == 0 || to.height < top) {
        to = terrain_at(g, x2, y - 16);
        to.height += 16;
    }
    if ((to.kind & TER_GROUND) == 0 || to.height - from.height > 8) {
        return true;
    }
    return false;
}

/* ter_SurfaceKindAt, SKATE 1000:1296 */
uint8_t terrain_surface_at(game_t *g, int x, int y)
{
    y++;
    /* The original goes on outside the map, with a 16-bit index into its memory. */
    long index = (long)(x / 16) * g->map.height + y / 16;
    int half = (x / 8) % 2;
    if (index < 0 || index >= MAX_MAP_CELLS || half < 0) {
        g->outside_lookups++;
        return 0;
    }
    uint8_t attribute = g->tile_attributes[g->map.cells[index]].half[half];
    if ((attribute & 0x0F) == 15 - y % 16) {
        return (uint8_t)(attribute & 0xF0);
    }
    return 0;
}

/* An actor whose sprite's box spans x to x + 3. */
static bool spans(const game_t *g, const actor_t *a, int x)
{
    sprite_box_t box = sprite_box(g, a->sprite);
    return a->x <= x && x + 3 <= a->x + box.dx + box.w - 1;
}

/* col_FallDistance, SKATE 1000:0947 */
int collision_fall_distance(game_t *g, uint8_t mask, int distance, int x, int y)
{
    y++;
    if (distance > 16) {
        distance = 16;
    }
    for (int i = 1; i <= g->actor_top; i++) {
        const actor_t *a = &g->actors[i];
        if ((a->contact & mask) > 0 && spans(g, a, x) && a->y >= y && a->y < y + distance) {
            distance = a->y - y;
            g->landed = true;
        }
    }
    terrain_t t = terrain_at(g, x, y);
    int top = 15 - y % 16;
    if ((mask & t.kind) == 0 || t.height > top) {
        t = terrain_at(g, x, y + 16);
        t.height -= 16;
    }
    if ((mask & t.kind) == 0 || top - distance > t.height) {
        return distance;
    }
    if ((mask & TER_GROUND) > 0) {
        g->landed = true;
    }
    return top - t.height;
}

/* col_SnapToGround, SKATE 1000:0acf */
bool collision_snap_to_ground(const game_t *g, int x, int16_t *y, int mode)
{
    if (mode > 0) {
        for (int i = 1; i <= g->actor_top; i++) {
            const actor_t *a = &g->actors[i];
            if ((a->contact & TER_GROUND) > 0 && spans(g, a, x) && abs(a->y - *y - 1) <= 8) {
                *y = (int16_t)(a->y - 1);
                return false;
            }
        }
    }
    int top = 15 - *y % 16;
    int best = 9;
    for (int d = 16; d >= -16; d -= 16) {
        terrain_t t = terrain_at(g, x, *y - d);
        int height = t.height + d;
        if ((t.kind & TER_GROUND) > 0 && abs(height - top + 1) < abs(best)) {
            best = height - top + 1;
        }
    }
    if (abs(best) <= 8) {
        *y = (int16_t)(*y - best);
        return false;
    }
    if (mode == 1) {
        *y = (int16_t)(*y + 2);
    } else if (!g->player.front_in_air) {
        *y = (int16_t)(*y + 8);
    }
    return true;
}

/* col_IsColumnFree, SKATE 1000:145a */
bool collision_column_is_free(const game_t *g, int x, int top, int bottom, int foot_y)
{
    if (x >= g->map.width * 16 || x < 0) {
        return false;
    }
    for (int i = 1; i <= g->actor_top; i++) {
        const actor_t *a = &g->actors[i];
        sprite_box_t box = sprite_box(g, a->sprite);
        if (a->kind != KIND_FREE && (a->contact & TER_WALL) > 0 && a->x <= x && box.dx + a->x + box.w - 1 >= x + 3 &&
            a->y <= bottom && box.h + a->y - 1 + box.dy >= top) {
            return false;
        }
    }
    terrain_t t = terrain_at(g, x, foot_y);
    return !((t.kind & TER_WALL) > 0 && t.height > 15 - foot_y % 16);
}
