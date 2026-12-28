#include "isle/viewer/viewer.h"

#include <stdio.h>
#include <string.h>

#include "host/host.h"
#include "isle/render/colors.h"
#include "isle/render/images.h"
#include "isle/render/objects.h"
#include "isle/render/render.h"

enum {
    KEY_ESCAPE = 1,
    KEY_BACKSPACE = 14,
    KEY_R = 19,
    KEY_T = 20,
    KEY_C = 46,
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
    SCROLL_STEP = 8, /* pixels, as in the game */
    FIRST_EXTRAS = FIRST_DRAGON_IMAGE + 2 * DRAGON_IMAGES, /* behind them are the dragon's templates */
    BAR_PICTURE = 2, /* in its sheet */
    CHARACTERS_IN_ROW = 32,
    CHARACTERS_X = 32,
    CHARACTERS_Y = VIEW_H + 8,
    SKY_ROWS = 64, /* of two lines */
    SKY_TOP_COLOR = 79
};

/* The pictures that are only loaded when they are needed. */
static const struct {
    sheet_id_t sheet;
    const char *name;
} groups[] = {{SHEET_NEW_GAME, "NEW GAME"}, {SHEET_TITLE, "TITLE"}, {SHEET_BAR, "BAR"}};

enum {
    GROUP_COUNT = sizeof groups / sizeof groups[0]
};

/* What 1000:00ea gives the sides of an island. The computer's flag is random there on the islands 1 to 6. */
static const uint8_t computer_flags[ISLAND_COUNT] = {1, 2, 2, 2, 3, 3, 4, 4, 4, 3};
static const uint8_t computer_skins[ISLAND_COUNT] = {0, 1, 1, 1, 0, 0, 2, 2, 2, 1};

typedef struct picture {
    const sprite_t *sprite;
    const char *name;
    int number;
    bool on_sky; /* it has the colours of the story screens */
} picture_t;

typedef struct view {
    const assets_t *assets;
    int island; /* 1 to 10 */
    tile_map_t map; /* a copy: the animated tiles change in it */
    images_t images;
    uint8_t flag, skin; /* the computer's */
    camera_t camera;
    int scroll_x, scroll_y; /* -1, 0 or 1 while an arrow key is held */
    int picture; /* counted through all of them */
    bool mirrored, characters;
    int turn;
    bool quit;
} view_t;

/* ---- what is chosen ---- */

static void color_computer(view_t *view)
{
    images_color_side(&view->images, SET_COMPUTER, view->flag);
    images_color_dragon(&view->images, OWNER_COMPUTER, view->flag);
}

static void show_island(view_t *view, int island)
{
    uint8_t player_flag = island == ISLAND_COUNT ? 4 : 0;

    view->island = island;
    view->map = view->assets->islands[island - 1].map;
    view->camera.x = view->camera.y = 0;
    view->flag = computer_flags[island - 1];
    view->skin = computer_skins[island - 1];
    images_color_side(&view->images, SET_PLAYER, player_flag);
    images_color_dragon(&view->images, OWNER_PLAYER, player_flag);
    color_computer(view);
}

static void change_island(view_t *view, int step)
{
    int island = view->island + step;

    if (island >= 1 && island <= ISLAND_COUNT) {
        show_island(view, island);
    }
}

static int picture_count(void)
{
    int count = IMAGE_COUNT + FIRST_EXTRAS;

    for (int i = 0; i < GROUP_COUNT; i++) {
        count += sheet_infos[groups[i].sheet].sprite_count;
    }

    return count;
}

static void step_picture(view_t *view, int step)
{
    int count = picture_count();

    view->picture = (view->picture + step + count) % count;
}

static picture_t find_picture(const view_t *view)
{
    picture_t picture = {NULL, "PICTURE", 0, false};
    int number = view->picture;

    if (number < IMAGE_COUNT) {
        picture.sprite = &view->images.map[number];
        picture.number = number;
        return picture;
    }

    number -= IMAGE_COUNT;

    if (number < FIRST_EXTRAS) {
        picture.sprite = &view->images.extra[number];
        picture.name = "EXTRA";
        picture.number = number;
        picture.on_sky = number == 0 || (number >= 3 && number < FIRST_DRAGON_IMAGE - 1); /* SHEET_SCENES */
        return picture;
    }

    number -= FIRST_EXTRAS;
    int group = 0;

    while (number >= sheet_infos[groups[group].sheet].sprite_count) {
        number -= sheet_infos[groups[group].sheet].sprite_count;
        group++;
    }

    sheet_id_t sheet = groups[group].sheet;
    picture.sprite = &view->assets->sheets[sheet][number];
    picture.name = groups[group].name;
    picture.number = FIRST_LOADED + number;
    picture.on_sky = sheet_infos[sheet].palette == PALETTE_SCREEN;
    return picture;
}

/* ---- keys ---- */

static int clamp(int value, int max)
{
    if (value < 0) {
        return 0;
    }

    return value > max ? max : value;
}

static void scroll(view_t *view, int x, int y)
{
    view->camera.x = clamp(view->camera.x + x * SCROLL_STEP, view->map.width * TILE_SIZE - SCREEN_W);
    view->camera.y = clamp(view->camera.y + y * SCROLL_STEP, view->map.height * TILE_SIZE - VIEW_H);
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

static void handle_key(view_t *view, uint8_t key)
{
    switch (key) {
    case KEY_ESCAPE:
        view->quit = true;
        break;
    case KEY_PAGE_UP:
        change_island(view, 1);
        break;
    case KEY_PAGE_DOWN:
        change_island(view, -1);
        break;
    case KEY_SPACE:
        step_picture(view, 1);
        break;
    case KEY_BACKSPACE:
        step_picture(view, -1);
        break;
    case KEY_M:
        view->mirrored = !view->mirrored;
        break;
    case KEY_C:
        view->flag = (uint8_t)((view->flag + 1) % (FLAG_COLORS - 1));
        color_computer(view);
        break;
    case KEY_R:
        view->skin = (uint8_t)((view->skin + 1) % SIDE_SCHEME_COUNT);
        break;
    case KEY_T:
        view->characters = !view->characters;
        break;
    default:
        break;
    }
}

static void handle_event(view_t *view, const host_event_t *event)
{
    if (event->type == HOST_EVENT_QUIT) {
        view->quit = true;
        return;
    }

    bool down = event->type == HOST_EVENT_KEY_DOWN;

    if (!handle_arrow(view, event->scan_code, down) && down) {
        handle_key(view, event->scan_code);
    }
}

/* ---- the screen ---- */

static void draw_island(renderer_t *renderer, view_t *view)
{
    const island_t *island = &view->assets->islands[view->island - 1];
    int16_t order[MAX_OBJECTS];
    object_look_t look = {0};

    look.turn = view->turn;
    look.turn_mod4 = view->turn % 4;
    render_animate_tiles(&view->map, &view->assets->tiles, view->camera.x / TILE_SIZE, view->camera.y / TILE_SIZE,
                         view->turn);
    render_map(renderer, &view->assets->tiles, &view->map, view->camera);
    int count = objects_in_view(island->objects, island->object_count, view->camera, order);

    for (int i = 0; i < count; i++) {
        object_draw(renderer, &view->images, island->objects, order[i], &look, view->camera);
    }
}

/* scr_DrawSky, ISLE 1c2a:008a */
static void draw_sky(renderer_t *renderer)
{
    for (int i = 0; i < SKY_ROWS; i++) {
        render_fill(renderer, 0, 2 * i, SCREEN_W - 1, 2 * i + 1, (uint8_t)(SKY_TOP_COLOR - i));
    }

    render_fill(renderer, 0, 2 * SKY_ROWS, SCREEN_W - 1, SCREEN_H - 1, 0);
}

static void draw_picture(renderer_t *renderer, const image_view_t *picture, bool mirrored)
{
    int x = (SCREEN_W - picture->width) / 2, y = (VIEW_H - picture->height) / 2;

    if (mirrored) {
        render_put_mirrored(renderer, picture, x, y);
    } else {
        render_put(renderer, picture, x, y);
    }
}

static void draw_characters(renderer_t *renderer, const font_t *font)
{
    render_fill(renderer, 0, VIEW_H, SCREEN_W - 1, SCREEN_H - 1, 0);

    for (int i = 0; i < GLYPH_COUNT; i++) {
        render_put(renderer, &font->glyphs[i], CHARACTERS_X + i % CHARACTERS_IN_ROW * font->width,
                   CHARACTERS_Y + i / CHARACTERS_IN_ROW * font->height);
    }
}

static void draw_line(renderer_t *renderer, const view_t *view, const picture_t *picture)
{
    const font_t *font = &view->assets->font;
    char line[80];

    snprintf(line, sizeof line, "ISLAND %d  X %d Y %d  %s %d%s", view->island, view->camera.x, view->camera.y,
             picture->name, picture->number, view->mirrored ? " M" : "");
    render_fill(renderer, 0, 0, SCREEN_W - 1, font->height - 1, 0);
    render_text(renderer, font, 0, 0, line);
}

static void draw(renderer_t *renderer, view_t *view)
{
    picture_t picture = find_picture(view);

    render_set_draw_page(renderer, (uint8_t)(1 - renderer->draw_page));

    if (picture.on_sky) {
        draw_sky(renderer);
    } else {
        draw_island(renderer, view);
        render_fill(renderer, 0, VIEW_H, SCREEN_W - 1, SCREEN_H - 1, 0); /* an edited bar may have holes */
        render_put(renderer, &view->assets->sheets[SHEET_BAR][BAR_PICTURE].view, 0, VIEW_H);
    }

    draw_picture(renderer, &picture.sprite->view, view->mirrored);

    if (view->characters) {
        draw_characters(renderer, &view->assets->font);
    }

    draw_line(renderer, view, &picture);
    render_show_page(renderer, renderer->draw_page);
}

static void present(const renderer_t *renderer, const view_t *view)
{
    colors_t colors;
    uint8_t rgb[256][3];

    colors_init(&colors);

    if (find_picture(view).on_sky) {
        colors_set_screen(&colors);
    }

    colors_set_side(&colors, OWNER_PLAYER, 0);
    colors_set_side(&colors, OWNER_COMPUTER, view->skin);
    colors_to_rgb(&colors, rgb);
    host_present(render_shown_pixels(renderer), (const uint8_t(*)[3])rgb);
}

bool viewer_run(const assets_t *assets, int island)
{
    static renderer_t renderer;
    static view_t view;
    char error[256];
    uint32_t frame_start = host_time_ms(), scroll_start = frame_start;

    memset(&view, 0, sizeof view);
    view.assets = assets;
    view.picture = FIRST_SIDE_IMAGE;

    if (!images_init(&view.images, assets, error, sizeof error)) {
        host_show_error(error);
        return false;
    }

    show_island(&view, island);
    render_init(&renderer);

    while (!view.quit) {
        host_event_t event;
        uint32_t now = host_time_ms();

        if (now - frame_start >= FRAME_MS) {
            frame_start = now;
            view.turn = (view.turn + 1) % 0x7FFF;
        }

        if (now - scroll_start >= SCROLL_MS) {
            scroll_start = now;
            scroll(&view, view.scroll_x, view.scroll_y);
        }

        while (host_poll_event(&event)) {
            handle_event(&view, &event);
        }

        draw(&renderer, &view);
        present(&renderer, &view);
        host_sleep_ms(POLL_MS);
    }

    images_free(&view.images);
    return true;
}
