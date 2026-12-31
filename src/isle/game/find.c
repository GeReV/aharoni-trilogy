#include "isle/game/find.h"

#include <stdlib.h>

#include "isle/game/object_table.h"

enum {
    FARTHEST = 10000,
    TOUCHING_DISTANCE = 8,
    NEAR_DISTANCE = 96,
    BOW_REACH = 48,
    FARMERS = 20
};

static int distance_between(int x1, int y1, int x2, int y2)
{
    int across = abs(x1 - x2), down = abs(y1 - y2) * 2;

    return across > down ? across : down;
}

/* ---- the nearest one ---- */

static bool is_free_target(const object_t *o)
{
    return o->kind >= KIND_PEASANT && o->order != ORDER_TRAIN;
}

static bool is_peasant_or_home(const object_t *o)
{
    return o->kind == KIND_PEASANT || o->kind == KIND_HOME;
}

static bool is_unit(const object_t *o)
{
    return o->kind >= KIND_PEASANT && o->kind <= KIND_SPY;
}

/* The places that are nearer to one than a distance, for distance_between. */
typedef struct box {
    int left, top;
    unsigned width, height;
} box_t;

static box_t places_nearer(int x, int y, int distance)
{
    int down = (distance - 1) / 2;

    box_t box;

    box.left = x - distance + 1;
    box.top = y - down;
    box.width = (unsigned)(2 * distance - 1);
    box.height = (unsigned)(2 * down + 1);
    return box;
}

/* False if there are no objects at all: then the last result stays.
 * Most units search in every turn, through all the objects: on a 386 that is a large part of the game's work. So the test
 * that leaves out most of them comes first, and takes one comparison. */
static bool find_nearest(game_t *g, int number, bool (*is_wanted)(const object_t *o))
{
    const object_t *from = object_at(g, number), *nearest = NULL;
    const object_t *end = &g->objects[1] + g->object_count;
    const uint8_t owner = from->owner;
    int distance = FARTHEST;
    box_t nearer = places_nearer(from->x, from->y, distance);

    if (g->object_count == 0) {
        return false;
    }

    for (const object_t *o = &g->objects[1]; o < end; o++) {
        if ((unsigned)(o->x - nearer.left) >= nearer.width || o->owner == owner ||
            (unsigned)(o->y - nearer.top) >= nearer.height || !is_wanted(o)) {
            continue;
        }

        nearest = o;
        distance = distance_between(o->x, o->y, from->x, from->y);

        if (distance == 0) {
            break;
        }

        nearer = places_nearer(from->x, from->y, distance);
    }

    g->in_range = 0;
    g->touching = 0;
    g->nearest = (int16_t)(nearest == NULL ? 0 : object_number(g, nearest));
    g->nearest_distance = (int16_t)distance;
    return nearest != NULL;
}

void find_nearest_enemy(game_t *g, int number)
{
    if (!find_nearest(g, number, is_free_target)) {
        return;
    }

    if (g->nearest_distance <= TOUCHING_DISTANCE) {
        g->touching = g->nearest;
    }

    if (g->nearest_distance <= NEAR_DISTANCE) {
        g->in_range = g->nearest;
    }
}

void find_peasant_or_home(game_t *g, int number)
{
    find_nearest(g, number, is_peasant_or_home);
}

void find_enemy_in_range(game_t *g, int number)
{
    const object_t *o = object_at(g, number);
    int range = BOW_REACH;

    if (!find_nearest(g, number, is_unit)) {
        return;
    }

    if (o->order == ORDER_TRAIN) {
        range = extra_word(object_at(g, o->extra.unit.resident)->extra.building.reach);
    }

    if (g->nearest_distance <= range) {
        g->in_range = g->nearest;
    }
}

/* ---- by place ---- */

/* The place and the size are the original picture's, whatever is drawn in its place. */
static bool covers(const game_t *g, const object_t *o, int margin, int x, int y)
{
    int image = o->image + o->frame;

    if (image < 0 || image >= IMAGE_COUNT) {
        return false;
    }

    const sprite_t *sprite = &g->images.map[image];
    int left = o->x + sprite->box_dx - margin, top = o->y + sprite->box_dy - margin;

    return x >= left && x <= left + sprite->box_w + 2 * margin - 1 && y >= top &&
           y <= top + sprite->box_h + 2 * margin - 1;
}

static bool is_visible_building(const object_t *o)
{
    return o->kind > KIND_SITE && o->building;
}

static bool is_visible_unit(const object_t *o)
{
    return o->kind >= KIND_SITE && !o->building && o->kind <= KIND_HEALING && o->order != ORDER_TRAIN;
}

bool find_can_be_seen(const object_t *o)
{
    return is_visible_building(o) || is_visible_unit(o);
}

int find_among(const game_t *g, const object_t *objects, int count, int x, int y, int nth)
{
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 1; i <= count; i++) {
            const object_t *o = &objects[i];
            bool wanted = pass == 0 ? is_visible_building(o) : is_visible_unit(o);

            if (!wanted || !covers(g, o, pass == 0 ? 4 : 2, x, y)) {
                continue;
            }

            if (nth == 1) {
                return i;
            }

            nth--;
        }
    }

    return 0;
}

int find_at_point(const game_t *g, int x, int y, int nth)
{
    return find_among(g, g->objects, g->object_count, x, y, nth);
}

bool find_is_near_statue(const game_t *g, int x, int y, int owner)
{
    for (int i = 1; i <= g->object_count; i++) {
        const object_t *o = &g->objects[i];

        if (o->kind == KIND_STATUE && o->owner == owner && abs(o->x - x) <= 128 && abs(o->y - y) <= 64) {
            return true;
        }
    }

    return false;
}

int find_nearest_temple(const game_t *g, int x, int y, int owner)
{
    int best = 0, best_distance = FARTHEST;

    for (int i = 1; i <= g->object_count; i++) {
        const object_t *o = &g->objects[i];

        if (o->kind != KIND_TEMPLE || o->owner != owner) {
            continue;
        }

        int distance = distance_between(o->x, o->y, x, y);

        if (distance < best_distance) {
            best_distance = distance;
            best = i;
        }
    }

    return best;
}

/* ---- by what they are ---- */

bool find_is_live_target(game_t *g, int number)
{
    return is_free_target(object_at(g, number));
}

bool find_is_target(game_t *g, int number)
{
    return object_at(g, number)->kind >= KIND_PEASANT;
}

/* A peasant keeps the distance of the nearest enemy where others keep their building. */
int find_threatened_peasant(game_t *g, int owner, int spread)
{
    int best = 0, best_score = 5000;

    for (int i = 1; i < g->object_count; i++) {
        const object_t *o = &g->objects[i];
        int score = o->extra.unit.resident + game_random(g, spread); /* for every object */

        if (o->kind == KIND_PEASANT && o->owner == owner && score < best_score) {
            best = i;
            best_score = score;
        }
    }

    return best;
}

int find_emptiest_tower(const game_t *g, int owner)
{
    int best = 0, fewest = 500;

    for (int i = 1; i < g->object_count; i++) {
        const object_t *o = &g->objects[i];
        int occupants = extra_word(o->extra.building.occupants);

        if (o->kind == KIND_TOWER && o->owner == owner && occupants < extra_word(o->extra.building.capacity) &&
            occupants < fewest) {
            best = i;
            fewest = occupants;
        }
    }

    return best;
}

int find_random_farmer(game_t *g, int owner)
{
    int farmers[FARMERS], count = 0;

    for (int i = 1; i < g->object_count && count < FARMERS; i++) {
        const object_t *o = &g->objects[i];

        if (o->kind == KIND_PEASANT && o->owner == owner && o->order == ORDER_WORK) {
            farmers[count++] = i;
        }
    }

    return count > 0 ? farmers[game_random(g, count)] : 0;
}

/* Towers and fountains are preferred, homes are not, and there is some chance in it. */
int find_building_to_attack(game_t *g, int side)
{
    const side_t *home = &g->sides[side];
    int best = 0, best_score = FARTHEST;

    for (int i = 1; i <= g->object_count; i++) {
        const object_t *o = &g->objects[i];

        if (o->kind < KIND_HOME || o->owner != OWNER_PLAYER) {
            continue;
        }

        int score = distance_between(o->x, o->y, home->home_x, home->home_y);

        if (o->kind == KIND_TOWER) {
            score -= 50;
        } else if (o->kind == KIND_HOME) {
            score += 20;
        } else if (o->kind >= KIND_OIL) {
            score -= 70;
        }

        score += game_random(g, 150);

        if (score < best_score) {
            best_score = score;
            best = i;
        }
    }

    return best;
}
