#include "skate/viewer/viewer.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "host/host.h"
#include "skate/render/colors.h"
#include "skate/render/render.h"
#include "skate/render/sprite_table.h"

enum {
    KEY_ESCAPE = 1,
    KEY_BACKSPACE = 14,
    KEY_B = 48,
    KEY_M = 50,
    KEY_SPACE = 57,
    KEY_UP = 72,
    KEY_PAGE_UP = 73,
    KEY_LEFT = 75,
    KEY_RIGHT = 77,
    KEY_DOWN = 80,
    KEY_PAGE_DOWN = 81
};

enum {
    FRAME_MS = 110,
    SCROLL_MS = 40,
    POLL_MS = 5,
    SCROLL_X = 8, /* pixels, as in the game */
    SCROLL_Y = 4,
    LINE_LENGTH = 40,
    FADED_IN = 252, /* where the game's fade-in ends, and its last colour that fades */
    LAST_FADED = 236
};

typedef struct view {
    const assets_t *assets;
    int map_index;
    tile_map_t map; /* a copy: the animated tiles change in it */
    sprite_table_t sprites;
    colors_t colors;
    camera_t camera;
    int scroll_x, scroll_y; /* -1, 0 or 1 while an arrow key is held */
    int slot;
    bool mirrored, behind;
    int frame_count;
    bool quit;
} view_t;

/* As lvl_Init, SKATE 1000:75fa, and the intro set them. */
static const uint8_t backgrounds[MAP_COUNT][3] = {
    {15, 15, 63}, {15, 15, 63}, {7, 7, 32}, {0, 0, 0}, {0, 48, 63}, {0, 0, 63}, {0, 32, 63}, {0, 0, 0}, {0, 0, 63},
};

static void show_map(view_t *view, int index)
{
    const uint8_t *background = backgrounds[index];

    view->map_index = index;
    view->map = view->assets->maps[index];
    view->camera.x = view->camera.y = 0;
    view->slot = FIRST_LEVEL_SLOT;
    sprite_table_load(&view->sprites, view->assets,
                      index == MAP_INTRO ? SPRITES_INTRO : (sprite_set_t)(SPRITES_LEVEL0 + index));
    colors_init(&view->colors);
    colors_set_background(&view->colors, background[0], background[1], background[2]);
    colors_set_level(&view->colors, FADED_IN, 1, LAST_FADED);

    if (index == MAP_INTRO) { /* scn_IntroCredits, SKATE 19c7:01a9 */
        colors_set(&view->colors, 0xF2, 40, 40, 45);
        colors_set(&view->colors, 0xF3, 33, 33, 38);
        colors_set(&view->colors, 0xF4, 26, 26, 31);
        colors_set(&view->colors, 0xF5, 15, 15, 20);
    }
}

static void change_map(view_t *view, int step)
{
    int index = view->map_index + step;

    if (index >= 0 && index < MAP_COUNT) {
        show_map(view, index);
    }
}

static void step_sprite(view_t *view, int step)
{
    do {
        view->slot = (view->slot + step + SPRITE_SLOTS) % SPRITE_SLOTS;
    } while (view->sprites.slots[view->slot] == NULL);
}

static int clamp(int value, int max)
{
    if (value < 0) {
        return 0;
    }

    return value > max ? max : value;
}

static void scroll(view_t *view, int x, int y)
{
    view->camera.x = clamp(view->camera.x + x * SCROLL_X, view->map.width * TILE_SIZE - SCREEN_W);
    view->camera.y = clamp(view->camera.y + y * SCROLL_Y, view->map.height * TILE_SIZE - PLAYFIELD_H);
}

/* An arrow key moves at once, so that a short tap always does, and goes on while it is held. */
static void hold(int *held, int direction, bool down)
{
    if (down) {
        *held = direction;
    } else if (*held == direction) {
        *held = 0;
    }
}

static bool handle_arrow(view_t *view, uint8_t key, bool down)
{
    int x = 0, y = 0;

    switch (key) {
    case KEY_LEFT:
        x = -1;
        break;
    case KEY_RIGHT:
        x = 1;
        break;
    case KEY_UP:
        y = -1;
        break;
    case KEY_DOWN:
        y = 1;
        break;
    default:
        return false;
    }

    hold(x != 0 ? &view->scroll_x : &view->scroll_y, x + y, down);

    if (down) {
        scroll(view, x, y);
    }

    return true;
}

static void handle_event(view_t *view, const host_event_t *event)
{
    if (event->type == HOST_EVENT_QUIT) {
        view->quit = true;
        return;
    }

    bool down = event->type == HOST_EVENT_KEY_DOWN;

    if (handle_arrow(view, event->scan_code, down) || !down) {
        return;
    }

    switch (event->scan_code) {
    case KEY_ESCAPE:
        view->quit = true;
        break;
    case KEY_PAGE_UP:
        change_map(view, 1);
        break;
    case KEY_PAGE_DOWN:
        change_map(view, -1);
        break;
    case KEY_SPACE:
        step_sprite(view, 1);
        break;
    case KEY_BACKSPACE:
        step_sprite(view, -1);
        break;
    case KEY_M:
        view->mirrored = !view->mirrored;
        break;
    case KEY_B:
        view->behind = !view->behind;
        break;
    default:
        break;
    }
}

static void draw_sprite(renderer_t *renderer, const view_t *view)
{
    const sprite_t *sprite = view->sprites.slots[view->slot];
    int x = view->camera.x + (SCREEN_W - sprite->view.width) / 2 - sprite->dx;
    int y = view->camera.y + (PLAYFIELD_H - sprite->view.height) / 2 - sprite->dy;

    if (view->behind) {
        render_sprite_behind(renderer, sprite, x, y, 2, 2, view->camera); /* these divisors: moves with the map */
    } else {
        render_sprite_facing(renderer, sprite, x, y, view->mirrored ? -1 : 1, view->camera);
    }
}

static void draw_line(renderer_t *renderer, const view_t *view)
{
    const font_t *font = &view->assets->fonts[0];
    char name[16], line[80];

    snprintf(name, sizeof name, view->map_index == MAP_INTRO ? "INTRO" : "LEVEL %d", view->map_index);
    snprintf(line, sizeof line, "%s  X %d Y %d  SPRITE %02X%s%s", name, view->camera.x, view->camera.y,
             (unsigned)view->slot, view->mirrored ? " M" : "", view->behind ? " B" : "");
    render_fill(renderer, 0, 0, SCREEN_W - 1, font->height - 1, 0);
    render_text(renderer, font, 0, 0, line);
}

static void draw(renderer_t *renderer, view_t *view)
{
    const tile_set_t *set = &view->assets->tile_sets[view->map_index];

    if (view->map_index != MAP_INTRO) { /* the intro does not animate its tiles */
        render_animate_tiles(&view->map, set, view->camera.x / TILE_SIZE, view->camera.y / TILE_SIZE,
                             view->frame_count);
    }

    render_set_draw_page(renderer, (uint8_t)(1 - renderer->draw_page));
    render_tile_map(renderer, set, &view->map, view->camera);
    draw_sprite(renderer, view);
    /* On every picture: a mirrored sprite can leave pixels in the panel. */
    render_put(renderer, &view->assets->panel, 0, PLAYFIELD_H);
    draw_line(renderer, view);
    render_show_page(renderer, renderer->draw_page);
}

void viewer_run(const assets_t *assets, int map)
{
    static renderer_t renderer;
    static view_t view;
    uint32_t frame_start = host_time_ms(), scroll_start = frame_start;

    memset(&view, 0, sizeof view);
    view.assets = assets;
    show_map(&view, map);
    render_init(&renderer);
    render_panel(&renderer, &assets->panel);

    while (!view.quit) {
        host_event_t event;
        uint8_t rgb[256][3];
        uint32_t now = host_time_ms();

        if (now - frame_start >= FRAME_MS) {
            frame_start = now;
            view.frame_count++;
        }

        if (now - scroll_start >= SCROLL_MS) {
            scroll_start = now;
            scroll(&view, view.scroll_x, view.scroll_y);
        }

        while (host_poll_event(&event)) {
            handle_event(&view, &event);
        }

        draw(&renderer, &view);
        colors_to_rgb(&view.colors, rgb);
        host_present(render_shown_pixels(&renderer), (const uint8_t(*)[3])rgb);
        host_sleep_ms(POLL_MS);
    }
}
