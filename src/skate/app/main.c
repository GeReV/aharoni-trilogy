/* skate: The Skateboard Kid. See print_usage.
 *
 * Without an assets folder, the game extracts one from DATA1.RSC to DATA3.RSC, SONG.MBK and SPEAKER.MUS when it finds
 * them (see find_assets.h). --extract does it on purpose, and then ends. The high scores are kept in "hiscores", in the
 * original's form, in the current folder.
 * Exit: 0 the player chose the end, 1 error, 2 usage. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef HOST_USE_SDL_MAIN
#include <SDL3/SDL_main.h>
#endif

#include "host/host.h"
#include "skate/app/extract_command.h"
#include "skate/app/find_assets.h"
#include "skate/game/game.h"
#include "skate/game/songs.h"
#include "skate/render/render.h"

const host_program_t host_program = {"skate", "The Skateboard Kid"};

enum {
    MAX_TEXT = 1024
};

typedef struct arguments {
    const char *assets_directory;
    const char *data;
    bool extract, force;
    sound_mode_t sound;
} arguments_t;

static void print_usage(FILE *out)
{
    fputs("usage: skate [--sound adlib|speaker] [--assets DIR]\n"
          "       skate --extract [DATA] [--force] [--assets DIR]\n"
          "  --sound adlib|speaker  the sound card the original would ask for (adlib if not given)\n"
          "  --assets DIR           the folder with the extracted art\n"
          "  --extract [DATA]       extract the art from the folder DATA, or from the DATA1.RSC found, and end\n"
          "  --force                with --extract: replace an assets folder, edits and all\n"
          "  --help                 show this\n"
          "Keys: the arrows or the number pad ride and climb, Ins or Z jumps, number-pad 5 or X grabs, Space fires,\n"
          "comma and full stop choose an item and Enter uses it, F1 pauses, F2 changes the detail,\n"
          "Ctrl+S turns the sound off and on, Ctrl+Esc gives up a life and Esc the game.\n"
          "The high scores are kept in the file hiscores in the current folder.\n",
          out);
}

static bool parse_sound(const char *text, sound_mode_t *sound)
{
    if (strcmp(text, "adlib") == 0) {
        *sound = SOUND_ADLIB;
        return true;
    }

    if (strcmp(text, "speaker") == 0) {
        *sound = SOUND_SPEAKER;
        return true;
    }

    return false;
}

static bool parse_arguments(int argc, char **argv, arguments_t *arguments)
{
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--sound") == 0 && i + 1 < argc) {
            if (!parse_sound(argv[++i], &arguments->sound)) {
                return false;
            }
        } else if (strcmp(argv[i], "--assets") == 0 && i + 1 < argc) {
            arguments->assets_directory = argv[++i];
        } else if (strcmp(argv[i], "--extract") == 0) {
            arguments->extract = true;

            if (i + 1 < argc && strncmp(argv[i + 1], "--", 2) != 0) {
                arguments->data = argv[++i];
            }
        } else if (strcmp(argv[i], "--force") == 0) {
            arguments->force = true;
        } else {
            return false;
        }
    }

    return !arguments->force || arguments->extract;
}

static int fail(const char *error, assets_t *assets, songs_t *songs)
{
    host_show_error(error);
    songs_free(songs);
    assets_free(assets);
    return 1;
}

int main(int argc, char **argv)
{
    arguments_t arguments;
    char error[MAX_TEXT];
    static songs_t songs;

    if (argc > 1 && strcmp(argv[1], "--help") == 0) {
        print_usage(stdout);
        return 0;
    }

    memset(&arguments, 0, sizeof arguments);
    arguments.sound = SOUND_ADLIB;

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

    if (assets == NULL || !game_check_assets(assets, error, sizeof error) ||
        !songs_load(&songs, directory, error, sizeof error)) {
        return fail(error, assets, &songs);
    }

    if (!host_init(host_program.title, error, sizeof error)) {
        return fail(error, assets, &songs);
    }

    atexit(host_shutdown); /* the game leaves with exit() from wherever it is */

    game_options_t options;
    memset(&options, 0, sizeof options);
    options.seed = (uint32_t)time(NULL);
    options.scores_path = "hiscores";
    options.songs = &songs;
    options.sound = arguments.sound;
    options.key_repeat = true;
    game_run(assets, &options);
    songs_free(&songs);
    assets_free(assets);
    return 0;
}
