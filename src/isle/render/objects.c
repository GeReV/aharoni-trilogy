#include "isle/render/objects.h"

#include <assert.h>

enum {
    MARGIN = 32, /* objects are looked for so far beyond the view: to the left, the right and below */
    SMALL_CRACKS = 22,
    LARGE_CRACKS = 16,
    CRACKED_HP = 40,
    RUINED_HP = 20
};

/* From KIND_HOME on. eng_FlagPos, ISLE 2690:01e8 */
static const int8_t flag_places[KIND_HEALING - KIND_HOME + 1][2] = {
    {0, -1},  {-12, -1}, {-10, -3}, {6, -6},  {-2, -10}, {-8, 0},
    {-2, -9}, {-4, -23}, {-1, -12}, {-8, 12}, {8, 16},   {8, 16},
};

static const int8_t ship_flags_right[3][2] = {{22, -22}, {9, -10}, {35, -16}};
static const int8_t ship_flags_left[3][2] = {{33, -22}, {20, -16}, {46, -10}};

/* ---- which, and in which order ---- */

static void swap(int16_t *a, int16_t *b)
{
    int16_t kept = *a;

    *a = *b;
    *b = kept;
}

/* Moves the first of order[low] to order[high] to its place, with the objects that are not nearer before it, and returns the
 * place. */
static int split_by_y(const object_t *objects, int16_t *order, int low, int high)
{
    int pivot = objects[order[low]].y;
    int i = low + 1, j = high;

    while (i <= j) {
        while (i <= j && objects[order[i]].y <= pivot) {
            i++;
        }

        while (j >= i && objects[order[j]].y > pivot) {
            j--;
        }

        if (i < j) {
            swap(&order[i], &order[j]);
        }
    }

    swap(&order[j], &order[low]);
    return j;
}

/* Sorts by y, step by step as the original's quicksort. It does not keep the order of objects with the same y, of which
 * every island has some: these steps decide which is in front. The original calls itself for the two parts; here they wait
 * in a list, which holds separate parts of two objects or more. SortByY, ISLE 1f50:0f6b */
static void sort_by_y(const object_t *objects, int16_t *order, int count)
{
    struct {
        int low, high;
    } waiting[MAX_OBJECTS / 2 + 1];

    int used = 1;

    waiting[0].low = 0;
    waiting[0].high = count - 1;

    while (used > 0) {
        used--;
        int low = waiting[used].low, high = waiting[used].high;
        int middle = split_by_y(objects, order, low, high);

        if (middle - 1 > low) {
            waiting[used].low = low;
            waiting[used++].high = middle - 1;
        }

        if (middle + 1 < high) {
            waiting[used].low = middle + 1;
            waiting[used++].high = high;
        }
    }
}

int objects_in_view(const object_t *objects, int count, camera_t camera, int16_t order[MAX_OBJECTS])
{
    int used = 0;

    for (int i = 1; i <= count; i++) {
        const object_t *object = &objects[i];

        if (object->kind > KIND_FREE && object->x >= camera.x - MARGIN && object->x <= camera.x + SCREEN_W + MARGIN &&
            object->y >= camera.y && object->y <= camera.y + VIEW_H + MARGIN) {
            order[used++] = (int16_t)i;
        }
    }

    if (used > 1) {
        sort_by_y(objects, order, used);
    }

    return used;
}

/* ---- one of them ---- */

static bool is_unit(const object_t *object)
{
    return object->kind >= KIND_PEASANT && object->kind <= KIND_SPY;
}

/* A unit that fights is drawn a little to the side. */
static int step_aside(const object_t *object)
{
    if (!is_unit(object)) {
        return 0;
    }

    switch (object->mode) {
    case MODE_FIGHTING:
        return object->facing < 0 ? 6 : -4;
    case MODE_STRIKING:
        return object->facing < 0 ? 10 : -10;
    default:
        return 0;
    }
}

/* The turn can be below 0, and then so is its remainder: the original shows the three pictures before the flags. */
static const sprite_t *flag_of(const images_t *images, const object_t *object, int phase)
{
    assert(object->owner <= OWNER_COMPUTER && phase > -4 && phase < 4);
    return &images->map[object->owner * SIDE_IMAGES + FIRST_FLAG + phase];
}

static bool can_crack(const object_t *object)
{
    return object->kind >= KIND_MONASTERY && object->kind <= KIND_WIND_MILL && object->kind != KIND_STATUE;
}

void object_draw(renderer_t *r,
                 const images_t *images,
                 const object_t *objects,
                 int number,
                 const object_look_t *look,
                 camera_t camera)
{
    const object_t *object = &objects[number];

    if (object->order == ORDER_TRAIN) { /* it is inside a building */
        return;
    }

    int image = object->image + object->frame, x = object->x + step_aside(object), y = object->y;

    if (object->kind == KIND_FIRE_BALL || object->kind == KIND_PARTICLE) {
        y -= object->extra.air.height;
    }

    /* A unit under the group command flashes, and so does the marked one, faster. */
    if ((look->turn_mod4 == 0 && is_unit(object) && object->extra.unit.resident == -1) ||
        (look->blink && look->marked == number)) {
        image += SET_HIGHLIGHTED * SIDE_IMAGES;
    }

    /* The original stops the program here with "Error #4". */
    if (image < 0 || image >= IMAGE_COUNT) {
        return;
    }

    render_on_map(r, &images->map[image], x, y, object->facing, camera);

    if (object->kind >= KIND_HOME && object->kind <= KIND_HEALING) {
        const int8_t *place = flag_places[object->kind - KIND_HOME];
        render_on_map(r, flag_of(images, object, look->turn_mod4), x + place[0], y + place[1], 0, camera);
    }

    if (can_crack(object) && object->hp < CRACKED_HP) {
        int cracks = object->hp < RUINED_HP ? LARGE_CRACKS : SMALL_CRACKS;
        render_on_map(r, &images->map[cracks], x, y, 0, camera);
    }

    if (object->kind == KIND_SHIP && object->mode != MODE_SHIP_REAR) {
        const int8_t(*places)[2] = object->facing < 0 ? ship_flags_left : ship_flags_right;

        for (int i = 0; i < 3; i++) {
            render_on_map(r, flag_of(images, object, look->turn % 4), x + places[i][0], y + places[i][1], 0, camera);
        }
    }
}
