/* isle_view: look at Dragon Isles' islands and pictures, and extract the art. See print_usage.
 * Exit: 0 done, 1 error, 2 usage. */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#ifdef HOST_USE_SDL_MAIN
#include <SDL3/SDL_main.h>
#endif

#include "host/host.h"
#include "isle/app/extract_command.h"
#include "isle/app/find_assets.h"
#include "isle/render/render.h"
#include "isle/viewer/viewer.h"

const host_program_t host_program = {"isle_view", "Dragon Isles"};

enum {
    MAX_TEXT = 1024
};

typedef struct arguments {
    const char *assets_directory;
    const char *data;
    bool extract, force;
    int island;
} arguments_t;

static void print_usage(FILE *out)
{
    fputs("usage: isle_view [--assets DIR] [ISLAND]\n"
          "       isle_view --extract [DATA] [--force] [--assets DIR]\n"
          "  ISLAND            1 to 10\n"
          "  --assets DIR      the folder with the extracted art\n"
          "  --extract [DATA]  extract the art from the folder DATA, or from the IMAGES.RSC found, and end\n"
          "  --force           with --extract: replace an assets folder, edits and all\n"
          "  --help            show this\n",
          out);
    fputs(host_option_help(), out);
    fputs("Arrows scroll, PgUp and PgDn change the island, Space and Backspace the picture. M mirrors\n"
          "the picture. C changes the computer's flag, R the skin of its people. T shows the characters\n"
          "of the font, Esc quits.\n",
          out);
}

static bool parse_island(const char *text, int *island)
{
    if (strcmp(text, "10") == 0) {
        *island = ISLAND_COUNT;
        return true;
    }

    if (text[0] < '1' || text[0] > '9' || text[1] != '\0') {
        return false;
    }

    *island = text[0] - '0';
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
        } else if (!host_take_option(argc, argv, &i) && !parse_island(argv[i], &arguments->island)) {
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
    arguments.island = 1;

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

    if (assets == NULL || !host_init("Dragon Isles: islands", error, sizeof error)) {
        host_show_error(error);
        assets_free(assets);
        return 1;
    }

    bool ran = viewer_run(assets, arguments.island);
    host_shutdown();
    assets_free(assets);
    return ran ? 0 : 1;
}
