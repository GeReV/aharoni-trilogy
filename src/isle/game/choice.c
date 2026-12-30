#include "isle/game/choice.h"

#include "isle/game/repairs.h"
#include "isle/game/wait.h"

enum {
    FRAME_INNER = 9,
    FRAME_OUTER = 10,
    POINTER_HALF = 4, /* the pointer's picture begins so much before its place */
    POINTER_W = 16,
    POINTER_H = 11,
    FAR_COLUMN = 200, /* an area in another column counts as so much further */
    FARTHEST = 10000
};

void choice_clear(game_t *g)
{
    g->area_count = 0;
}

void choice_add(game_t *g, int x1, int y1, int x2, int y2, uint8_t key)
{
    if (g->area_count >= MAX_AREAS) {
        return; /* the original wrote past its table */
    }

    area_t *area = &g->areas[g->area_count++];

    area->x = (int16_t)x1;
    area->y = (int16_t)y1;
    area->w = (int16_t)(x2 - x1 + 1);
    area->h = (int16_t)(y2 - y1 + 1);
    area->key = key;
}

/* HighlightArea, ISLE 242a:0383 */
static void draw_frame(game_t *g, const area_t *a)
{
    render_outline(&g->renderer, a->x, a->y, a->x + a->w - 1, a->y + a->h - 1, FRAME_INNER);
    render_outline(&g->renderer, a->x - 1, a->y - 1, a->x + a->w, a->y + a->h, FRAME_OUTER);
}

/* ---- the keyboard ---- */

/* The nearest area above (-1) or below (1), or the same if there is none. NearestVertical, ISLE 242a:0413 */
static int nearest_vertical(const game_t *g, int current, int direction)
{
    const area_t *from = &g->areas[current];
    int best = current, best_distance = FARTHEST;

    for (int i = 0; i < g->area_count; i++) {
        int distance = (g->areas[i].y - from->y) * direction;

        if (distance > 0 && g->areas[i].x != from->x) {
            distance += FAR_COLUMN;
        }

        if (distance > 0 && distance < best_distance) {
            best = i;
            best_distance = distance;
        }
    }

    return best;
}

static uint8_t choose_by_keyboard(game_t *g, uint8_t page)
{
    int current = 0;

    while (true) {
        const area_t *a = &g->areas[current];

        draw_frame(g, a);

        do {
            wait_choice(g);
        } while (!keys_waiting(&g->keys));

        render_copy_rect(&g->renderer, page, (uint8_t)(1 - page), (a->x - 2) / 4 * 4, a->y - 2, a->w / 4 * 4 + 16,
                         a->h + 4);

        uint8_t key = keys_read(&g->keys);

        switch (key) {
        case SC_RIGHT:
            current += current < g->area_count - 1;
            break;
        case SC_LEFT:
            current -= current > 0;
            break;
        case SC_UP:
            current = nearest_vertical(g, current, -1);
            break;
        case SC_DOWN:
            current = nearest_vertical(g, current, 1);
            break;
        case SC_SPACE:
        case SC_ENTER:
            return a->key;
        case SC_ESC:
            return key;
        default:
            break;
        }
    }
}

/* ---- the mouse ---- */

typedef struct pointer {
    int x, y;
} pointer_t;

/* A row less than the pointer has: where its last row is over a frame, the frame's line stays. */
static void remove_pointer(game_t *g, uint8_t page, pointer_t at)
{
    render_copy_rect(&g->renderer, page, (uint8_t)(1 - page), (at.x - POINTER_HALF) / 4 * 4, at.y - POINTER_HALF,
                     POINTER_W, POINTER_H);
}

static void move_pointer(game_t *g, uint8_t page, pointer_t *at)
{
    pointer_t now;

    mouse_place(&g->mouse, &now.x, &now.y);

    if (now.x == at->x && now.y == at->y) {
        return;
    }

    remove_pointer(g, page, *at);
    render_put(&g->renderer, &g->images.map[IMAGE_POINTER].view, now.x - POINTER_HALF, now.y - POINTER_HALF);
    *at = now;
}

/* The last one of those under the pointer, or NULL. Their right and lower edges are a pixel further than they look. */
static const area_t *area_at(const game_t *g, pointer_t at)
{
    for (int i = g->area_count - 1; i >= 0; i--) {
        const area_t *a = &g->areas[i];

        if (at.x >= a->x && at.x <= a->x + a->w && at.y >= a->y && at.y <= a->y + a->h) {
            return a;
        }
    }

    return NULL;
}

/* One round. True when the player has chosen, and then key says what. */
static bool look_at_mouse(game_t *g, uint8_t page, pointer_t *at, uint8_t *key)
{
    bool done = false;

    move_pointer(g, page, at);

    if (keys_waiting(&g->keys)) {
        uint8_t typed = keys_read(&g->keys);

        if (typed == SC_ESC || typed == SC_SPACE) {
            *key = typed;
            done = true;
        }
    }

    if (mouse_is_down(&g->mouse, MOUSE_LEFT)) {
        const area_t *hit = area_at(g, *at);

        if (hit != NULL) {
            draw_frame(g, hit);

            while (mouse_is_down(&g->mouse, MOUSE_LEFT)) {
                wait_choice(g);
            }

            *key = hit->key;
            done = true;
        }
    }

    if (mouse_pressed(&g->mouse, MOUSE_RIGHT)) {
        *key = 0; /* the original never sets the key that the right button stands for */
        done = true;
    }

    return done;
}

static uint8_t choose_by_mouse(game_t *g, uint8_t page)
{
    pointer_t at = {160, 96};
    uint8_t key = 0;

    do {
        wait_choice(g);
    } while (!look_at_mouse(g, page, &at, &key));

    remove_pointer(g, page, at);
    mouse_pressed(&g->mouse, MOUSE_LEFT);
    mouse_pressed(&g->mouse, MOUSE_RIGHT);
    mouse_center(&g->mouse);
    return key;
}

uint8_t choice_wait(game_t *g, uint8_t page)
{
    render_copy_page(&g->renderer, (uint8_t)(1 - page), page);
    render_set_draw_page(&g->renderer, (uint8_t)(1 - page));

    if (!g->mouse.key_control) {
        return choose_by_mouse(g, page);
    }

    if (g->area_count == 0) {
        keys_flush(&g->keys);

        /* The original returns no key, so Space may not go on to the next object (defect 24). */
        uint8_t key = wait_key(g);

        return key == SC_SPACE && repair_is_on(g, REPAIR_NEXT_BY_SPACE) ? key : 0;
    }

    return choose_by_keyboard(g, page);
}
