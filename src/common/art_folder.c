#include "common/art_folder.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/manifest.h"
#include "common/read_file.h"
#include "host/files.h"

enum {
    MAX_PATH_LENGTH = 512,
    MAX_NAME = 16,
    MAX_TEXT = 1024,
    BASE_COUNT = 4
};

/* ---- making it ---- */

art_owner_t art_manifest_owner(const char *folder, const char *game, bool takes_unnamed)
{
    char path[FOLDER_SWAP_MAX_PATH];
    int length = snprintf(path, sizeof path, "%s/%s", folder, MANIFEST_NAME);
    size_t size = 0;

    if (length < 0 || length >= FOLDER_SWAP_MAX_PATH || files_kind(path) != FILE_KIND_FILE) {
        return ART_NONE;
    }

    char *text = (char *)read_file(path, &size);
    cJSON *manifest = text != NULL ? cJSON_Parse(text) : NULL;
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(manifest, "game");
    const char *name = cJSON_GetStringValue(item);
    art_owner_t owner = ART_OTHER;

    if (manifest == NULL) {
        owner = ART_UNREADABLE;
    } else if (item == NULL ? takes_unnamed : name != NULL && strcmp(name, game) == 0) {
        owner = ART_OURS;
    }

    cJSON_Delete(manifest);
    free(text);
    return owner;
}

art_owner_t art_folder_owner(const art_source_t *source, const char *folder)
{
    return art_manifest_owner(folder, source->game, false);
}

static bool check_output(const art_source_t *source, const char *out, bool force, char *error, size_t error_size)
{
    file_kind_t kind = files_kind(out);

    if (kind == FILE_KIND_FILE) {
        snprintf(error, error_size, "%s exists and is not a folder", out);
        return false;
    }

    if (kind == FILE_KIND_NONE || files_directory_is_empty(out)) {
        return true;
    }

    switch (art_folder_owner(source, out)) {
    case ART_NONE:
        snprintf(error, error_size, "%s is not an assets folder (it has no %s); choose another folder with --assets",
                 out, MANIFEST_NAME);
        return false;
    case ART_OTHER:
        snprintf(error, error_size, "%s has the art of another game; choose another folder with --assets", out);
        return false;
    case ART_UNREADABLE:
        snprintf(error, error_size, "%s/%s cannot be read, so the folder stays; choose another one with --assets", out,
                 MANIFEST_NAME);
        return false;
    case ART_OURS:
        break;
    }

    if (!force) {
        snprintf(error, error_size, "%s already exists and may hold your edits; use --force to replace it", out);
        return false;
    }

    return true;
}

/* The old folder goes with all that is in it. The game's own files may be the player's only copy. */
static bool check_no_data(const art_source_t *source, const char *out, char *error, size_t error_size)
{
    if (files_kind(out) == FILE_KIND_NONE) {
        return true;
    }

    for (const char *const *name = source->data_names; *name != NULL; name++) {
        if (files_tree_may_have(out, *name)) {
            snprintf(error, error_size,
                     "%s cannot be replaced: the game's own files (%s) are in it, or part of it cannot be read; move "
                     "them out first",
                     out, *name);
            return false;
        }
    }

    return true;
}

bool art_folder_restore(const art_source_t *source, const char *folder, char *error, size_t error_size)
{
    folder_swap_t swap;

    return folder_swap_init(&swap, &source->swap, folder, error, error_size) &&
           folder_swap_restore(&swap, error, error_size);
}

bool art_folder_extract(const art_source_t *source,
                        const char *data,
                        const char *out,
                        bool force,
                        char *error,
                        size_t error_size)
{
    folder_swap_t swap;

    /* Nothing is removed before check_output has had its say. */
    if (!folder_swap_init(&swap, &source->swap, out, error, error_size) ||
        !folder_swap_restore(&swap, error, error_size) ||
        !check_output(source, swap.folder, force, error, error_size) ||
        !check_no_data(source, swap.folder, error, error_size) || !folder_swap_begin(&swap, error, error_size)) {
        return false;
    }

    if (!source->extract(data, swap.fresh, error, error_size)) {
        folder_swap_cancel(&swap);
        return false;
    }

    return folder_swap_end(&swap, error, error_size);
}

/* ---- finding it ---- */

/* The folders searched, in order. Each ends in a separator, or is "" for the current one. */
static bool base_folder(const char *program, int index, char *base, size_t size)
{
    static const char *const above_program[] = {"", "../", "../../"};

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

void art_folder_for(const char *data, char *art, size_t size)
{
    size_t end = strlen(data);

    while (end > 1 && is_separator(data[end - 1])) {
        end--;
    }

    size_t name = end;

    while (name > 0 && !is_separator(data[name - 1])) {
        name--;
    }

    if (is_orig(data + name, end - name)) {
        snprintf(art, size, "%.*sassets", (int)name, data);
    } else if (end > 0 && is_separator(data[end - 1])) { /* the root */
        snprintf(art, size, "%.*sassets", (int)end, data);
    } else {
        snprintf(art, size, "%.*s/assets", (int)end, data);
    }
}

/* Whether the first of the game's files is there. */
static bool has_data(const art_source_t *source, const char *folder)
{
    const char *name = source->data_names[0];
    char lower[MAX_NAME] = "", path[MAX_PATH_LENGTH];

    for (size_t i = 0; name[i] != '\0' && i + 1 < sizeof lower; i++) {
        lower[i] = (char)tolower((unsigned char)name[i]);
    }

    return (join(path, sizeof path, folder, name) && files_kind(path) == FILE_KIND_FILE) ||
           (join(path, sizeof path, folder, lower) && files_kind(path) == FILE_KIND_FILE);
}

bool art_folder_find_data(const art_source_t *source,
                          const char *program,
                          char *data,
                          size_t data_size,
                          char *art,
                          size_t art_size)
{
    static const char *const folders[] = {"./", "orig/"};

    for (int index = 0; index < BASE_COUNT * 2; index++) {
        char base[MAX_PATH_LENGTH];

        if (base_folder(program, index / 2, base, sizeof base) && join(data, data_size, base, folders[index % 2]) &&
            has_data(source, data) && join(art, art_size, base, "assets")) {
            return true;
        }
    }

    return false;
}

static void
tell_no_art(const art_source_t *source, const char *program, const char *others, char *error, size_t error_size)
{
    char other[MAX_PATH_LENGTH + 64] = "";

    if (others[0] != '\0') {
        snprintf(other, sizeof other, "%s has the art of another game.\n\n", others);
    }

    snprintf(error, error_size,
             "%sThere is no assets folder of this game and no %s in the current folder, nor in or up to two "
             "folders above\n%s\n\nPut the files of your copy of the game beside the program and start it again, or "
             "name an assets folder with --assets DIR.",
             other, source->data_names[0], program);
}

const char *art_folder_find(const art_source_t *source, const char *program, char *error, size_t error_size)
{
    static char path[MAX_PATH_LENGTH];
    char data[MAX_PATH_LENGTH], others[MAX_PATH_LENGTH] = "";

    for (int index = 0; index < BASE_COUNT; index++) {
        char base[MAX_PATH_LENGTH];

        if (!base_folder(program, index, base, sizeof base) || !join(path, sizeof path, base, "assets")) {
            continue;
        }

        if (!art_folder_restore(source, path, error, error_size)) {
            return NULL;
        }

        switch (art_folder_owner(source, path)) {
        case ART_OURS:
        case ART_UNREADABLE: /* perhaps a slip in our manifest, which the loader will report */
            return path;
        case ART_OTHER:
            if (others[0] == '\0') {
                memcpy(others, path, sizeof others);
            }
            break;
        case ART_NONE:
            break;
        }
    }

    if (!art_folder_find_data(source, program, data, sizeof data, path, sizeof path)) {
        tell_no_art(source, program, others, error, error_size);
        return NULL;
    }

    printf("Extracting the art from %s...\n", data);
    fflush(stdout);
    return art_folder_extract(source, data, path, false, error, error_size) ? path : NULL;
}

int art_folder_extract_command(const art_source_t *source,
                               const char *program,
                               const char *command,
                               const char *data,
                               const char *art,
                               bool force)
{
    char found[MAX_PATH_LENGTH], out[MAX_PATH_LENGTH], error[MAX_TEXT];

    if (data != NULL) {
        snprintf(found, sizeof found, "%s", data);
        art_folder_for(found, out, sizeof out);
    } else if (!art_folder_find_data(source, program, found, sizeof found, out, sizeof out)) {
        fprintf(stderr,
                "%s: There is no %s here, in orig/, beside the program or up to two folders above it. Name "
                "its folder: --extract DATA\n",
                command, source->data_names[0]);
        return 1;
    }

    if (art != NULL) {
        snprintf(out, sizeof out, "%s", art);
    }

    if (!art_folder_extract(source, found, out, force, error, sizeof error)) {
        fprintf(stderr, "%s: %s\n", command, error);
        return 1;
    }

    printf("%s: wrote %s\n", command, out);
    return 0;
}
