/* skate_view: look at The Skateboard Kid's levels and sprites, and extract the art. See print_usage.
 * Exit: 0 done, 1 error, 2 usage. */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#ifdef HOST_USE_SDL_MAIN
#include <SDL3/SDL_main.h>
#endif

#include "host/host.h"
#include "skate/app/extract_command.h"
#include "skate/app/find_assets.h"
#include "skate/render/render.h"
#include "skate/viewer/viewer.h"

const host_program_t host_program = {"skate_view", "The Skateboard Kid"};

enum {
    MAX_TEXT = 1024
};

typedef struct arguments {
    const char *assets_directory;
    const char *data;
    bool extract, force;
    int map;
} arguments_t;

static void print_usage(FILE *out)
{
    fputs("usage: skate_view [--assets DIR] [LEVEL]\n"
          "       skate_view --extract [DATA] [--force] [--assets DIR]\n"
          "  LEVEL             0 to 7, or intro\n"
          "  --assets DIR      the folder with the extracted art\n"
          "  --extract [DATA]  extract the art from the folder DATA, or from the DATA1.RSC found, and end\n"
          "  --force           with --extract: replace an assets folder, edits and all\n"
          "  --help            show this\n",
          out);
    fputs(host_option_help(), out);
    fputs("Arrows scroll, PgUp and PgDn change the level, Space and Backspace the sprite. M mirrors\n"
          "the sprite, B draws it behind the level, Esc quits.\n",
          out);
}

static bool parse_level(const char *text, int *map)
{
    if (strcmp(text, "intro") == 0) {
        *map = MAP_INTRO;
        return true;
    }

    if (text[0] < '0' || text[0] >= '0' + LEVEL_COUNT || text[1] != '\0') {
        return false;
    }

    *map = text[0] - '0';
    return true;
}

static bool parse_arguments(int argc, char **argv, arguments_t *arguments)
{
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--assets") == 0 && i + 1 < argc) {
            arguments->assets_directory = argv[++i];
        } else if (strcmp(argv[i], "--extract") == 0) {
            arguments->extract = true;

            if (i + 1 < argc && strncmp(argv[i + 1], "--", 2) != 0) {
                arguments->data = argv[++i];
            }
        } else if (strcmp(argv[i], "--force") == 0) {
            arguments->force = true;
        } else if (!host_take_option(argc, argv, &i) && !parse_level(argv[i], &arguments->map)) {
            return false;
        }
    }

    return !arguments->force || arguments->extract;
}

int main(int argc, char **argv)
{
    arguments_t arguments;
    char error[MAX_TEXT];

    if (argc > 1 && strcmp(argv[1], "--help") == 0) {
        print_usage(stdout);
        return 0;
    }

    memset(&arguments, 0, sizeof arguments);

    if (!parse_arguments(argc, argv, &arguments)) {
        print_usage(stderr);
        return 2;
    }

    if (arguments.extract) {
        return extract_command(arguments.data, arguments.assets_directory, arguments.force);
    }

    const char *directory = arguments.assets_directory != NULL ? arguments.assets_directory : find_assets();

    if (directory == NULL) {
        return 1;
    }

    host_show_loading();
    host_set_picture_size(SCREEN_W, SCREEN_H);
    assets_t *assets = assets_load(directory, error, sizeof error);

    if (assets == NULL || !host_init("The Skateboard Kid: levels", error, sizeof error)) {
        host_show_error(error);
        assets_free(assets);
        return 1;
    }

    viewer_run(assets, arguments.map);
    host_shutdown();
    assets_free(assets);
    return 0;
}
