/* view.h: all that a picture of the island shows, as a record. Every such picture is drawn from one, and smooth motion
 * draws records whose places lie between those of two turns. */
#ifndef ISLE_GAME_VIEW_H
#define ISLE_GAME_VIEW_H

#include "isle/game/game.h"
#include "isle/render/objects.h"

enum {
    SLIDE_END = 256,
    FARTHEST_SLIDE = 32, /* in a turn; what goes further was put somewhere */
    VIEW_PARTS = 6 /* of a dragon: the head, up to three of the body, the rear and the tail */
};

typedef struct view_dragon {
    bool visible;
    bool head_first; /* the head is farther than the tail */
    uint8_t state; /* dragon_state_t */
    int8_t facing; /* of the rider's actions */
    int count;
    int16_t x[VIEW_PARTS], y[VIEW_PARTS]; /* in the air; from the head to the tail */
    int16_t shadow_y[VIEW_PARTS]; /* on the ground */
    uint8_t pictures[VIEW_PARTS]; /* among the dragon's own */
} view_dragon_t;

typedef struct view {
    tile_map_t map;
    camera_t camera;
    object_t objects[MAX_OBJECTS + 1];
    uint32_t serials[MAX_OBJECTS + 1];
    int count;
    int16_t order[MAX_OBJECTS]; /* the numbers of those in view, the farthest first */
    int order_count;
    object_look_t look;
    view_dragon_t dragons[SIDES];
    int far_dragon; /* the one that is drawn first */
} view_t;

void view_record(const game_t *g, view_t *view);

/* The ground, and then what is on it and above it, on the draw page. The second half of eng_DrawAll, ISLE 1f50:1736 */
void view_draw(const view_t *view, const assets_t *assets, const images_t *images, renderer_t *r);
void view_draw_things(const view_t *view, const images_t *images, renderer_t *r);

/* What "from" shows, with everything on its way to its place in "to", the next turn: progress goes from 0 to SLIDE_END.
 * What cannot be on its way there stands still: something else in the same slot, what was put somewhere, what goes in or
 * out of a building, a ship that turns round, a dragon that starts again at home. */
void view_between(const view_t *from, const view_t *to, int progress, view_t *between);

#endif
