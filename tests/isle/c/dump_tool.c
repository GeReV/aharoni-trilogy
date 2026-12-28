/* dump_tool: the C code's side of the tests in tests/isle/tools. See print_usage. Exit: 0 done, 1 error, 2 usage. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include "isle/extract/extract.h"
#include "isle/render/assets.h"
#include "isle/render/images.h"
#include "isle/render/objects.h"
#include "isle/render/render.h"

/* A command that loads the art. It gets what stands after ASSETS. */
typedef struct command {
    const char *name;
    int argument_count;
    int (*run)(const assets_t *assets, char **args);
} command_t;

static void print_usage(FILE *out)
{
    fputs("usage: isle_dump_tool extract DATA OUT [--force]\n"
          "       isle_dump_tool sprites ASSETS SHEET\n"
          "       isle_dump_tool tiles ASSETS\n"
          "       isle_dump_tool glyphs ASSETS\n"
          "       isle_dump_tool island ASSETS N\n"
          "       isle_dump_tool images ASSETS COLOR0 COLOR1\n"
          "       isle_dump_tool map ASSETS N X Y TURN\n"
          "       isle_dump_tool view ASSETS N X Y TURN COLOR0 COLOR1\n"
          "  extract   turn the game's files in DATA into the assets folder OUT\n"
          "  --force   replace an assets folder, edits and all\n"
          "  SHEET     0 map, 1 units, 2 scenes, 3 window, 4 dragon, 5 new game, 6 title, 7 bar\n"
          "  N         1 to 10. Prints the cells, the objects and the sides, as the original stores them\n"
          "  COLOR     0 to 4, the flags of the player and the computer. Prints both tables of pictures, as on an "
          "island;\n"
          "            a place without one is 0 0\n"
          "  X Y       the view's corner in the map, in pixels\n"
          "  TURN      the count of turns, for the animated tiles\n"
          "An image is a line WIDTH HEIGHT, then one byte for each pixel.\n",
          out);
}

static int extract(const char *data, const char *out, bool force)
{
    char error[512];

    if (!extract_assets(data, out, force, error, sizeof error)) {
        fprintf(stderr, "isle_dump_tool: %s\n", error);
        return 1;
    }

    return 0;
}

/* A number from min to max, or false after telling. */
static bool parse_number(const char *text, int min, int max, int *value)
{
    char *end;
    long number = strtol(text, &end, 10);

    if (end == text || *end != '\0' || number < min || number > max) {
        fprintf(stderr, "isle_dump_tool: %s is not a number from %d to %d\n", text, min, max);
        return false;
    }

    *value = (int)number;
    return true;
}

static void print_view(const image_view_t *view)
{
    printf("%d %d\n", view->width, view->height);

    for (int y = 0; y < view->height; y++) {
        fwrite(view->pixels + (size_t)y * (size_t)view->stride, 1, (size_t)view->width, stdout);
    }
}

static int print_sprites(const assets_t *assets, char **args)
{
    int sheet;

    if (!parse_number(args[0], 0, SHEET_COUNT - 1, &sheet)) {
        return 2;
    }

    for (int i = 0; i < sheet_infos[sheet].sprite_count; i++) {
        print_view(&assets->sheets[sheet][i].view);
    }

    return 0;
}

static int print_tiles(const assets_t *assets, char **args)
{
    (void)args;

    for (int i = 0; i < assets->tiles.count; i++) {
        print_view(&assets->tiles.tiles[i]);
    }

    return 0;
}

static int print_glyphs(const assets_t *assets, char **args)
{
    (void)args;

    for (int i = 0; i < GLYPH_COUNT; i++) {
        print_view(&assets->font.glyphs[i]);
    }

    return 0;
}

static void print_word(int value)
{
    putchar(value & 0xFF);
    putchar(value >> 8 & 0xFF);
}

static void print_object(const object_t *object)
{
    print_word(object->x);
    print_word(object->y);
    putchar(object->owner);
    putchar(object->kind & 0xFF);
    putchar(object->order & 0xFF);
    print_word(object->step_x);
    print_word(object->step_y);
    print_word(object->dest_x);
    print_word(object->dest_y);
    putchar(object->mode);
    print_word(object->image);
    print_word(object->frame);
    putchar(object->building);
    putchar(object->facing & 0xFF);
    print_word(object->full_hp);
    print_word(object->hp);
    fwrite(object->extra.bytes, 1, OBJECT_EXTRA_SIZE, stdout);
    print_word(object->strength);
}

static int print_island(const assets_t *assets, char **args)
{
    int number;

    if (!parse_number(args[0], 1, ISLAND_COUNT, &number)) {
        return 2;
    }

    const island_t *island = &assets->islands[number - 1];
    fwrite(island->map.cells, 1, (size_t)island->map.width * (size_t)island->map.height, stdout);

    for (int i = 1; i <= island->object_count; i++) {
        print_object(&island->objects[i]);
    }

    for (int i = 0; i < 2; i++) {
        print_word(island->sides[i].grow_limit);
        print_word(island->sides[i].home_x);
        print_word(island->sides[i].home_y);

        for (int kind = 0; kind < SIDE_KINDS; kind++) {
            print_word(island->sides[i].count[kind]);
        }
    }

    return 0;
}

/* The pictures as they are on an island. args: COLOR0 COLOR1. Returns the program's exit code. */
static int color_images(images_t *images, const assets_t *assets, char **args)
{
    char error[200];
    int colors[2];

    if (!parse_number(args[0], 0, FLAG_COLORS - 2, &colors[0]) ||
        !parse_number(args[1], 0, FLAG_COLORS - 2, &colors[1])) {
        return 2;
    }

    if (!images_init(images, assets, error, sizeof error)) {
        fprintf(stderr, "isle_dump_tool: %s\n", error);
        return 1;
    }

    images_load_extra(images, assets, EXTRA_ISLAND);

    for (int i = 0; i < 2; i++) {
        images_color_side(images, i == 0 ? SET_PLAYER : SET_COMPUTER, (uint8_t)colors[i]);
        images_color_dragon(images, i, (uint8_t)colors[i]);
    }

    return 0;
}

static int print_images(const assets_t *assets, char **args)
{
    static images_t images;
    int result = color_images(&images, assets, args);

    if (result != 0) {
        return result;
    }

    for (int i = 0; i < IMAGE_COUNT; i++) {
        print_view(&images.map[i].view);
    }

    for (int i = 0; i < EXTRA_COUNT; i++) {
        print_view(&images.extra[i].view);
    }

    images_free(&images);
    return 0;
}

static void print_page(const renderer_t *r, int height)
{
    image_view_t view;

    view.pixels = render_shown_pixels(r);
    view.stride = view.width = SCREEN_W;
    view.height = height;
    print_view(&view);
}

/* Draws the tiles of an island as they are at this turn. args: N X Y TURN */
static bool draw_map(renderer_t *r, const assets_t *assets, char **args, int *number, camera_t *camera, int *turn)
{
    static tile_map_t map; /* the animation changes it */

    if (!parse_number(args[0], 1, ISLAND_COUNT, number)) {
        return false;
    }

    map = assets->islands[*number - 1].map;

    if (!parse_number(args[1], 0, map.width * TILE_SIZE - SCREEN_W, &camera->x) ||
        !parse_number(args[2], 0, map.height * TILE_SIZE - VIEW_H, &camera->y) ||
        !parse_number(args[3], 0, 32767, turn)) {
        return false;
    }

    render_init(r);
    render_animate_tiles(&map, &assets->tiles, camera->x / TILE_SIZE, camera->y / TILE_SIZE, *turn);
    render_map(r, &assets->tiles, &map, *camera);
    return true;
}

static int print_map(const assets_t *assets, char **args)
{
    static renderer_t renderer;
    camera_t camera;
    int number, turn;

    if (!draw_map(&renderer, assets, args, &number, &camera, &turn)) {
        return 2;
    }

    print_page(&renderer, VIEW_H);
    return 0;
}

/* The map with what stands on it. */
static int print_objects(const assets_t *assets, char **args)
{
    static renderer_t renderer;
    static images_t images;
    int16_t order[MAX_OBJECTS];
    object_look_t look;
    camera_t camera;
    int number, turn;

    if (!draw_map(&renderer, assets, args, &number, &camera, &turn)) {
        return 2;
    }

    int result = color_images(&images, assets, args + 4);

    if (result != 0) {
        return result;
    }

    const island_t *island = &assets->islands[number - 1];
    int count = objects_in_view(island->objects, island->object_count, camera, order);
    memset(&look, 0, sizeof look);
    look.turn = turn;
    look.turn_mod4 = turn % 4;

    for (int i = 0; i < count; i++) {
        object_draw(&renderer, &images, island->objects, order[i], &look, camera);
    }

    print_page(&renderer, VIEW_H);
    images_free(&images);
    return 0;
}

static int run(const command_t *command, const char *folder, char **args)
{
    char error[512];
    assets_t *assets = assets_load(folder, error, sizeof error);

    if (assets == NULL) {
        fprintf(stderr, "isle_dump_tool: %s\n", error);
        return 1;
    }

#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif

    int result = command->run(assets, args);
    assets_free(assets);
    return result;
}

int main(int argc, char **argv)
{
    static const command_t commands[] = {
        {"sprites", 1, print_sprites}, {"tiles", 0, print_tiles},   {"glyphs", 0, print_glyphs},
        {"island", 1, print_island},   {"images", 2, print_images}, {"map", 4, print_map},
        {"view", 6, print_objects},
    };

    if (argc > 1 && strcmp(argv[1], "--help") == 0) {
        print_usage(stdout);
        return 0;
    }

    bool force = argc == 5 && strcmp(argv[4], "--force") == 0;

    if ((argc == 4 || force) && strcmp(argv[1], "extract") == 0) {
        return extract(argv[2], argv[3], force);
    }

    for (size_t i = 0; i < sizeof commands / sizeof commands[0]; i++) {
        if (argc == 3 + commands[i].argument_count && strcmp(argv[1], commands[i].name) == 0) {
            return run(&commands[i], argv[2], argv + 3);
        }
    }

    print_usage(stderr);
    return 2;
}
