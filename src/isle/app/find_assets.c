#include "isle/app/find_assets.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "host/files.h"
#include "host/host.h"
#include "isle/extract/extract.h"

enum {
    MAX_PATH_LENGTH = 512,
    MAX_MESSAGE = 2048,
    BASE_COUNT = 4
};

/* The folders searched, in order: the current one, the program's, and up to two above the program's, which is where
 * the project's folder is for build/ and build/Release/. Each ends in a separator, or is "" for the current one. */
static bool base_folder(int index, char *base, size_t size)
{
    static const char *const above_program[] = {"", "../", "../../"};
    const char *program = host_program_directory();

    if (index == 0) {
        base[0] = '\0';
        return true;
    }

    if (program[0] == '\0') {
        return false; /* the program's folder is unknown */
    }

    int length = snprintf(base, size, "%s%s", program, above_program[index - 1]);
    return length > 0 && (size_t)length < size;
}

static bool join(char *path, size_t size, const char *base, const char *name)
{
    int length = snprintf(path, size, "%s%s", base, name);

    return length > 0 && (size_t)length < size;
}

static bool is_separator(char c)
{
    return c == '/' || c == '\\';
}

/* Whether text, of this length, is "orig" in upper or lower case. */
static bool is_orig(const char *text, size_t length)
{
    static const char orig[] = "orig";

    if (length != sizeof orig - 1) {
        return false;
    }

    for (size_t i = 0; i < length; i++) {
        if (tolower((unsigned char)text[i]) != orig[i]) {
            return false;
        }
    }

    return true;
}

void assets_folder_for(const char *data_folder, char *assets, size_t size)
{
    size_t end = strlen(data_folder);

    while (end > 1 && is_separator(data_folder[end - 1])) {
        end--;
    }

    size_t name = end;

    while (name > 0 && !is_separator(data_folder[name - 1])) {
        name--;
    }

    if (is_orig(data_folder + name, end - name)) {
        snprintf(assets, size, "%.*sassets", (int)name, data_folder);
    } else if (end > 0 && is_separator(data_folder[end - 1])) { /* the root */
        snprintf(assets, size, "%.*sassets", (int)end, data_folder);
    } else {
        snprintf(assets, size, "%.*s/assets", (int)end, data_folder);
    }
}

bool find_data(char *data, size_t data_size, char *assets, size_t assets_size)
{
    static const char *const folders[] = {"./", "orig/"};
    static const char *const names[] = {"IMAGES.RSC", "images.rsc"};

    for (int index = 0; index < BASE_COUNT * 2; index++) {
        char base[MAX_PATH_LENGTH], path[MAX_PATH_LENGTH];

        if (!base_folder(index / 2, base, sizeof base) || !join(data, data_size, base, folders[index % 2])) {
            continue;
        }

        for (size_t n = 0; n < sizeof names / sizeof names[0]; n++) {
            if (join(path, sizeof path, data, names[n]) && files_kind(path) == FILE_KIND_FILE &&
                join(assets, assets_size, base, "assets")) {
                return true;
            }
        }
    }

    return false;
}

static void show_no_assets(const char *others)
{
    char message[MAX_MESSAGE], other[MAX_PATH_LENGTH + 64] = "";

    if (others[0] != '\0') {
        snprintf(other, sizeof other, "%s has the art of another game.\n\n", others);
    }

    snprintf(message, sizeof message,
             "%sThere is no assets folder of this game and no IMAGES.RSC in the current folder, nor in or up to two "
             "folders above\n%s\n\nPut the files of your copy of the game beside the program and start it again, or "
             "name an assets folder with --assets DIR.",
             other, host_program_directory());
    host_show_error(message);
}

const char *find_assets(void)
{
    static char path[MAX_PATH_LENGTH];
    char data[MAX_PATH_LENGTH], others[MAX_PATH_LENGTH] = "", error[1024];

    for (int index = 0; index < BASE_COUNT; index++) {
        char base[MAX_PATH_LENGTH];

        if (!base_folder(index, base, sizeof base) || !join(path, sizeof path, base, "assets")) {
            continue;
        }

        if (!assets_restore(path, error, sizeof error)) {
            host_show_error(error);
            return NULL;
        }

        switch (assets_owner(path)) {
        case ASSETS_OURS:
        case ASSETS_UNREADABLE: /* perhaps a slip in our manifest, which the loader will report */
            return path;
        case ASSETS_OTHER:
            if (others[0] == '\0') {
                memcpy(others, path, sizeof others);
            }
            break;
        case ASSETS_NONE:
            break;
        }
    }

    if (!find_data(data, sizeof data, path, sizeof path)) {
        show_no_assets(others);
        return NULL;
    }

    printf("Extracting the art from %s...\n", data);
    fflush(stdout);

    if (!extract_assets(data, path, false, error, sizeof error)) {
        host_show_error(error);
        return NULL;
    }

    return path;
}
