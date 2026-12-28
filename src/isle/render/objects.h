/* objects.h: draws what stands on the map. */
#ifndef ISLE_RENDER_OBJECTS_H
#define ISLE_RENDER_OBJECTS_H

#include <stdbool.h>
#include <stdint.h>

#include "isle/render/images.h"
#include "isle/render/render.h"

/* What the drawing needs to know beside the objects. */
typedef struct object_look {
    int turn;
    int turn_mod4; /* the original counts it on its own */
    bool blink; /* whether the marked unit is highlighted now */
    int marked; /* the number of the marked unit, 0: none */
} object_look_t;

/* The visible ones of objects[1] to objects[count], from the farthest to the nearest: puts their numbers into order and
 * returns how many there are. The first half of eng_DrawAll, ISLE 1f50:1736 */
int objects_in_view(const object_t *objects, int count, camera_t camera, int16_t order[MAX_OBJECTS]);

/* A unit, building or effect, with its flags and cracks. eng_DrawObject, ISLE 1f50:0c4c */
void object_draw(renderer_t *r,
                 const images_t *images,
                 const object_t *objects,
                 int number,
                 const object_look_t *look,
                 camera_t camera);

#endif
