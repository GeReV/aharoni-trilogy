#include "skate/extract/extract.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/read_file.h"
#include "host/files.h"
#include "skate/extract/blocks.h"
#include "skate/extract/write.h"
#include "skate/render/sheets.h"
#include "third_party/cjson/cJSON.h"

/* The swapping of folders is a copy of Super Kof's extract.c. */

enum {
    MAX_PATH_LENGTH = 512
};

static bool join(char *path, size_t size, const char *folder, const char *name)
{
    int length = snprintf(path, size, "%s/%s", folder, name);

    return length > 0 && (size_t)length < size;
}

assets_owner_t assets_owner(const char *folder)
{
    char path[MAX_PATH_LENGTH];
    size_t size = 0;

    if (!join(path, sizeof path, folder, MANIFEST_NAME) || files_kind(path) != FILE_KIND_FILE) {
        return ASSETS_NONE;
    }

    char *text = (char *)read_file(path, &size);
    cJSON *manifest = text != NULL ? cJSON_Parse(text) : NULL;
    const char *game = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(manifest, "game"));
    assets_owner_t owner = ASSETS_OTHER;

    if (manifest == NULL) {
        owner = ASSETS_UNREADABLE;
    } else if (game != NULL && strcmp(game, MANIFEST_GAME) == 0) {
        owner = ASSETS_OURS;
    }

    cJSON_Delete(manifest);
    free(text);
    return owner;
}

static bool check_output(const char *out, bool force, char *error, size_t error_size)
{
    file_kind_t kind = files_kind(out);

    if (kind == FILE_KIND_FILE) {
        snprintf(error, error_size, "%s exists and is not a folder", out);
        return false;
    }

    if (kind == FILE_KIND_NONE || files_directory_is_empty(out)) {
        return true;
    }

    switch (assets_owner(out)) {
    case ASSETS_NONE:
        snprintf(error, error_size, "%s is not an assets folder (it has no %s); choose another folder with --assets",
                 out, MANIFEST_NAME);
        return false;
    case ASSETS_OTHER:
        snprintf(error, error_size, "%s has the art of another game; choose another folder with --assets", out);
        return false;
    case ASSETS_UNREADABLE:
        snprintf(error, error_size, "%s/%s cannot be read, so the folder stays; choose another one with --assets", out,
                 MANIFEST_NAME);
        return false;
    case ASSETS_OURS:
        break;
    }

    if (!force) {
        snprintf(error, error_size, "%s already exists and may hold your edits; use --force to replace it", out);
        return false;
    }

    return true;
}

/* Folders this program makes, <out>.new and <out>.old, carry EXTRACT_MARKER while they exist. Only those are removed or
 * moved back: a player may well keep a copy of their own under either name. */
static bool is_ours(const char *folder)
{
    char marker[MAX_PATH_LENGTH];

    return files_kind(folder) == FILE_KIND_DIRECTORY && join(marker, sizeof marker, folder, EXTRACT_MARKER) &&
           files_kind(marker) == FILE_KIND_FILE;
}

static bool mark(const char *folder)
{
    char marker[MAX_PATH_LENGTH];

    if (!join(marker, sizeof marker, folder, EXTRACT_MARKER)) {
        return false;
    }

    FILE *file = fopen(marker, "wb");
    if (file == NULL) {
        return false;
    }

    fputs("The Skateboard Kid's --extract made this folder while it worked; it may be deleted.\n", file);
    return fclose(file) == 0;
}

static void unmark(const char *folder)
{
    char marker[MAX_PATH_LENGTH];

    if (join(marker, sizeof marker, folder, EXTRACT_MARKER)) {
        remove(marker);
    }
}

/* A run that was stopped part way may have moved the old folder to <out>.old and not yet put the new one in its
 * place: it goes back. Or it may have left its mark in <out> itself. */
static bool restore(const char *out, const char *old, char *error, size_t error_size)
{
    bool is_free =
        files_kind(out) == FILE_KIND_NONE || (files_kind(out) == FILE_KIND_DIRECTORY && files_directory_is_empty(out));

    if (is_free && is_ours(old) && assets_owner(old) == ASSETS_OURS) {
        if (!files_remove_tree(out) || rename(old, out) != 0) {
            snprintf(error, error_size, "cannot move %s back to %s", old, out);
            return false;
        }
    }
    if (files_kind(out) == FILE_KIND_DIRECTORY) {
        unmark(out);
    }
    return true;
}

/* Clears the way for a work folder: ours goes, an empty one too; anything else is the player's. */
static bool clear_work_folder(const char *folder, char *error, size_t error_size)
{
    if (files_kind(folder) == FILE_KIND_NONE) {
        return true;
    }
    if (is_ours(folder) || (files_kind(folder) == FILE_KIND_DIRECTORY && files_directory_is_empty(folder))) {
        if (!files_remove_tree(folder)) {
            snprintf(error, error_size, "cannot remove %s, left from an earlier run; please delete it", folder);
            return false;
        }
        return true;
    }
    snprintf(error, error_size, "%s is in the way: the game needs that name while it extracts; move or rename it",
             folder);
    return false;
}

/* Puts fresh in the place of out, keeping the old folder until the new one is there. */
static bool swap_in(const char *out, const char *fresh, const char *old, char *error, size_t error_size)
{
    bool had_old = files_kind(out) != FILE_KIND_NONE;

    if (had_old && (!mark(out) || rename(out, old) != 0)) {
        unmark(out);
        snprintf(error, error_size, "cannot move %s aside", out);
        return false;
    }
    if (rename(fresh, out) != 0) {
        snprintf(error, error_size, "cannot rename %s to %s", fresh, out);
        if (had_old && rename(old, out) == 0) {
            unmark(out);
        }
        return false;
    }
    unmark(out);
    if (had_old) {
        files_remove_tree(old); /* the art is in place; what is left of the old folder goes on the next run */
    }
    return true;
}

typedef struct folders {
    char out[MAX_PATH_LENGTH], fresh[MAX_PATH_LENGTH], old[MAX_PATH_LENGTH];
} folders_t;

static bool name_folders(folders_t *folders, const char *out_dir, char *error, size_t error_size)
{
    size_t length = strlen(out_dir);

    /* "assets/" is "assets": tab completion adds the separator. */
    while (length > 1 && (out_dir[length - 1] == '/' || out_dir[length - 1] == '\\')) {
        length--;
    }

    if (length + sizeof ".new" > MAX_PATH_LENGTH) {
        snprintf(error, error_size, "%s: the path is too long", out_dir);
        return false;
    }

    memcpy(folders->out, out_dir, length);
    folders->out[length] = '\0';
    snprintf(folders->fresh, sizeof folders->fresh, "%s.new", folders->out);
    snprintf(folders->old, sizeof folders->old, "%s.old", folders->out);
    return true;
}

bool assets_restore(const char *folder, char *error, size_t error_size)
{
    folders_t folders;

    return name_folders(&folders, folder, error, error_size) && restore(folders.out, folders.old, error, error_size);
}

/* The old folder goes with all that is in it. The game's own files may be the player's only copy. */
static bool check_no_data(const char *out, char *error, size_t error_size)
{
    static const char *const names[] = {"DATA1.RSC", "DATA2.RSC", "DATA3.RSC"};

    if (files_kind(out) == FILE_KIND_NONE) {
        return true;
    }

    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        if (files_tree_may_have(out, names[i])) {
            snprintf(error, error_size,
                     "%s cannot be replaced: the game's own files (%s) are in it, or part of it cannot be read; move "
                     "them out first",
                     out, names[i]);
            return false;
        }
    }

    return true;
}

/* Everything that can be in the way. Nothing is removed before check_output has had its say. */
static bool prepare(const folders_t *folders, bool force, char *error, size_t error_size)
{
    if (!restore(folders->out, folders->old, error, error_size) ||
        !check_output(folders->out, force, error, error_size) || !check_no_data(folders->out, error, error_size) ||
        !clear_work_folder(folders->fresh, error, error_size)) {
        return false;
    }

    if (files_kind(folders->out) != FILE_KIND_NONE && !clear_work_folder(folders->old, error, error_size)) {
        return false;
    }

    if (is_ours(folders->old) && !files_remove_tree(folders->old)) { /* not needed now, but ours */
        snprintf(error, error_size, "cannot remove %s, left from an earlier run; please delete it", folders->old);
        return false;
    }

    return true;
}

static bool write_and_swap(const game_data_t *data, const folders_t *folders, char *error, size_t error_size)
{
    if (!files_make_directory(folders->fresh) || !mark(folders->fresh)) {
        files_remove_tree(folders->fresh);
        snprintf(error, error_size, "cannot write %s: cannot make %s", folders->out, folders->fresh);
        return false;
    }

    if (!write_assets(data, folders->fresh, error, error_size) ||
        !swap_in(folders->out, folders->fresh, folders->old, error, error_size)) {
        files_remove_tree(folders->fresh);
        return false;
    }

    return true;
}

bool extract_assets(const char *data_folder, const char *out_dir, bool force, char *error, size_t error_size)
{
    folders_t folders;
    game_data_t data;

    if (!name_folders(&folders, out_dir, error, error_size) || !prepare(&folders, force, error, error_size) ||
        !blocks_load(&data, data_folder, error, error_size)) {
        return false;
    }

    bool done = write_and_swap(&data, &folders, error, error_size);
    blocks_free(&data);
    return done;
}
