/* isle: Dragon Isles. See print_usage.
 *
 * Without an assets folder, the game extracts one from the original's files when it finds them (see find_assets.h).
 * --extract does it on purpose, and then ends. Saved games and scores are kept in the original's form, in the current
 * folder.
 * Exit: 0 the player chose the end, 1 error, 2 usage. */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#ifdef HOST_USE_SDL_MAIN
#include <SDL3/SDL_main.h>
#endif

#include "common/pacer.h"
#include "host/host.h"
#include "isle/app/extract_command.h"
#include "isle/app/find_assets.h"
#include "isle/game/play.h"
#include "isle/render/render.h"

const host_program_t host_program = {"isle", "Dragon Isles"};

enum {
#ifdef __DOS__
    PLAYABLE = 0, /* the host has no mouse yet, and is not fast enough */
#else
    PLAYABLE = 1,
#endif
    MAX_TEXT = 1024
};

typedef struct arguments {
    const char *assets_directory;
    const char *data;
    bool extract, force;
    bool original, no_fixes;
    unsigned fps; /* 0: not given */
    bool hebrew, speaker, keyboard;
} arguments_t;

static void print_usage(FILE *out)
{
    fputs("usage: isle [OPTION ...] [--assets DIR]\n"
          "       isle --extract [DATA] [--force] [--assets DIR]\n"
          "  --original       the game as it was, without smooth motion and repairs\n"
          "  --no-fixes       keep the original's mistakes in the improved game\n"
          "  --fps N          so many pictures a second, 10 to 500; 30 if not given\n"
          "  --hebrew         start in Hebrew; Tab changes the language in the game\n"
          "  --speaker        the PC speaker's sound, not the AdLib card's\n"
          "  --keyboard       fly with the arrows, even if there is a mouse\n"
          "  --assets DIR     the folder with the extracted art\n"
          "  --extract [DATA] extract the art from the folder DATA, or from the IMAGES.RSC\n"
          "                   found, and end\n"
          "  --force          with --extract: replace an assets folder, edits and all\n"
          "  --help           show this\n",
          out);
    fputs(host_option_help(), out);
    fputs("F9 original or improved, F8 smooth motion, F7 AdLib or speaker, F6 30 or 60\n"
          "pictures, F5 repairs. The mouse or the arrows lead the dragon. The left button\n"
          "or Space opens what is under the pointer, and in a fight hits; the right button\n"
          "or Enter shows the report, and in a fight parries. B spits fire, G gives a unit\n"
          "an order. To the units on command: F follow, D defend, A attack, S go free.\n"
          "O shows the options, M the island and L the land.\n"
          "Saved games (slot1.sav and so on) and score.dat are kept in the current folder.\n",
          out);
}

static bool wants_help(int argc, char **argv)
{
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0) {
            return true;
        }
    }

    return false;
}

static bool parse_arguments(int argc, char **argv, arguments_t *arguments)
{
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--original") == 0) {
            arguments->original = true;
        } else if (strcmp(argv[i], "--no-fixes") == 0) {
            arguments->no_fixes = true;
        } else if (strcmp(argv[i], "--fps") == 0 && i + 1 < argc) {
            if (!pacer_parse_fps(argv[++i], &arguments->fps)) {
                return false;
            }
        } else if (strcmp(argv[i], "--hebrew") == 0) {
            arguments->hebrew = true;
        } else if (strcmp(argv[i], "--speaker") == 0) {
            arguments->speaker = true;
        } else if (strcmp(argv[i], "--keyboard") == 0) {
            arguments->keyboard = true;
        } else if (strcmp(argv[i], "--assets") == 0 && i + 1 < argc) {
            arguments->assets_directory = argv[++i];
        } else if (strcmp(argv[i], "--extract") == 0) {
            arguments->extract = true;

            if (i + 1 < argc && strncmp(argv[i + 1], "--", 2) != 0) {
                arguments->data = argv[++i];
            }
        } else if (strcmp(argv[i], "--force") == 0) {
            arguments->force = true;
        } else if (!host_take_option(argc, argv, &i)) {
            return false;
        }
    }

    return !arguments->force || arguments->extract;
}

static int play(const arguments_t *arguments)
{
    char error[MAX_TEXT];
    const char *directory = arguments->assets_directory != NULL ? arguments->assets_directory : find_assets();

    if (directory == NULL) {
        return 1;
    }

    host_show_loading();
    host_set_picture_size(SCREEN_W, SCREEN_H);
    assets_t *assets = assets_load(directory, error, sizeof error);

    songs_t songs = {0};

    if (assets == NULL || !songs_load(&songs, directory, error, sizeof error) ||
        !host_init(host_program.title, error, sizeof error)) {
        host_show_error(error);
        songs_free(&songs);
        assets_free(assets);
        return 1;
    }

    game_options_t options;
    memset(&options, 0, sizeof options);
    options.seed = (uint32_t)time(NULL);
    options.folder = ".";
    options.original = arguments->original;
    options.no_fixes = arguments->no_fixes;
    options.fps = arguments->fps;
    options.hebrew = arguments->hebrew;
    options.speaker = arguments->speaker || !host_has_chip(HOST_CHIP_OPL2);
    options.songs = &songs;
    options.keyboard = arguments->keyboard;
    options.key_repeat = true;
    int code = game_run(assets, &options);
    host_shutdown();
    songs_free(&songs);
    assets_free(assets);
    return code;
}

int main(int argc, char **argv)
{
    arguments_t arguments;

    if (wants_help(argc, argv)) {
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

    if (!PLAYABLE) {
        host_show_error("The game cannot be played under DOS yet. isle --extract works.");
        return 1;
    }

    return play(&arguments);
}
