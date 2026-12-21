/* dump_tool: the C code's side of the tests in tests/skate/tools. See print_usage. Exit: 0 done, 1 error, 2 usage. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include "skate/extract/extract.h"
#include "skate/render/render.h"

static void print_usage(FILE *out)
{
    fputs("usage: skate_dump_tool extract DATA OUT [--force]\n"
          "       skate_dump_tool sprite ASSETS SHEET INDEX\n"
          "       skate_dump_tool tile ASSETS MAP INDEX\n"
          "       skate_dump_tool glyph ASSETS FONT INDEX\n"
          "       skate_dump_tool level ASSETS MAP X Y FRAMES\n"
          "  extract   turn the game's files in DATA into the assets folder OUT\n"
          "  --force   replace an assets folder, edits and all\n"
          "  SHEET     0 common, 1 intro, 2 menu, 3 to 10 levels 0 to 7\n"
          "  MAP       0 to 7, 8 for the intro\n"
          "  FONT      0 to 2\n"
          "  INDEX     from 0, or all\n"
          "  X Y       the view's corner in the map, in pixels\n"
          "  FRAMES    the count of frames for the animated tiles; 0: leave them\n"
          "An image is a line WIDTH HEIGHT, then one byte for each pixel.\n",
          out);
}

static int extract(const char *data, const char *out, bool force)
{
    char error[512];

    if (!extract_assets(data, out, force, error, sizeof error)) {
        fprintf(stderr, "skate_dump_tool: %s\n", error);
        return 1;
    }

    return 0;
}

/* A number from 0 to max, or false. */
static bool parse_number(const char *text, int max, int *value)
{
    char *end;
    long number = strtol(text, &end, 10);

    if (end == text || *end != '\0' || number < 0 || number > max) {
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

/* Image index of a group (a sheet, a map's tiles, a font), and the group's size. NULL: no such group or image. */
static const image_view_t *
find_view(const assets_t *assets, const char *kind, const char *group_text, int index, int *count)
{
    int group;

    if (strcmp(kind, "sprite") == 0 && parse_number(group_text, SHEET_COUNT - 1, &group)) {
        *count = sheet_infos[group].sprite_count;
        return index < *count ? &assets->sheets[group][index].view : NULL;
    }

    if (strcmp(kind, "tile") == 0 && parse_number(group_text, MAP_COUNT - 1, &group)) {
        *count = assets->tile_sets[group].count;
        return index < *count ? &assets->tile_sets[group].tiles[index] : NULL;
    }

    if (strcmp(kind, "glyph") == 0 && parse_number(group_text, FONT_COUNT - 1, &group)) {
        *count = GLYPH_COUNT;
        return index < *count ? &assets->fonts[group].glyphs[index] : NULL;
    }

    return NULL;
}

static int print_images(const assets_t *assets, char **argv)
{
    bool all = strcmp(argv[4], "all") == 0;
    int first = 0, count = 0;

    if ((!all && !parse_number(argv[4], MAX_TILES, &first)) ||
        find_view(assets, argv[1], argv[3], first, &count) == NULL) {
        fprintf(stderr, "skate_dump_tool: no such image\n");
        return 2;
    }

    for (int i = first; i < (all ? count : first + 1); i++) {
        print_view(find_view(assets, argv[1], argv[3], i, &count));
    }

    return 0;
}

/* The playfield. args: MAP X Y FRAMES */
static int print_level(assets_t *assets, char **args)
{
    static renderer_t renderer;
    int index, frames;
    camera_t camera;

    if (!parse_number(args[0], MAP_COUNT - 1, &index)) {
        fprintf(stderr, "skate_dump_tool: no such map\n");
        return 2;
    }

    const tile_set_t *set = &assets->tile_sets[index];
    tile_map_t *map = &assets->maps[index];

    if (!parse_number(args[1], map->width * TILE_SIZE - SCREEN_W, &camera.x) ||
        !parse_number(args[2], map->height * TILE_SIZE - PLAYFIELD_H, &camera.y) ||
        !parse_number(args[3], 32767, &frames)) {
        fprintf(stderr, "skate_dump_tool: X, Y or FRAMES is out of range\n");
        return 2;
    }

    if (frames > 0) {
        render_animate_tiles(map, set, camera.x / TILE_SIZE, camera.y / TILE_SIZE, frames);
    }

    render_init(&renderer);
    render_tile_map(&renderer, set, map, camera);

    image_view_t view;
    view.pixels = render_shown_pixels(&renderer);
    view.stride = view.width = SCREEN_W;
    view.height = PLAYFIELD_H;
    print_view(&view);
    return 0;
}

static assets_t *load(const char *folder)
{
    char error[512];
    assets_t *assets = assets_load(folder, error, sizeof error);

    if (assets == NULL) {
        fprintf(stderr, "skate_dump_tool: %s\n", error);
    }

#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif

    return assets;
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--help") == 0) {
        print_usage(stdout);
        return 0;
    }

    bool force = argc == 5 && strcmp(argv[4], "--force") == 0;

    if ((argc == 4 || force) && strcmp(argv[1], "extract") == 0) {
        return extract(argv[2], argv[3], force);
    }

    if (argc == 7 && strcmp(argv[1], "level") == 0) {
        assets_t *assets = load(argv[2]);
        int result = assets != NULL ? print_level(assets, argv + 3) : 1;
        assets_free(assets);
        return result;
    }

    if (argc == 5 &&
        (strcmp(argv[1], "sprite") == 0 || strcmp(argv[1], "tile") == 0 || strcmp(argv[1], "glyph") == 0)) {
        assets_t *assets = load(argv[2]);
        int result = assets != NULL ? print_images(assets, argv) : 1;
        assets_free(assets);
        return result;
    }

    print_usage(stderr);
    return 2;
}
