#include "common/folder_swap.h"

#include <stdio.h>
#include <string.h>

#include "host/files.h"

static bool marker_path(const folder_swap_t *swap, char path[FOLDER_SWAP_MAX_PATH], const char *folder)
{
    int length = snprintf(path, FOLDER_SWAP_MAX_PATH, "%s/%s", folder, swap->rules->marker);

    return length > 0 && length < FOLDER_SWAP_MAX_PATH;
}

static bool is_marked(const folder_swap_t *swap, const char *folder)
{
    char marker[FOLDER_SWAP_MAX_PATH];

    return files_kind(folder) == FILE_KIND_DIRECTORY && marker_path(swap, marker, folder) &&
           files_kind(marker) == FILE_KIND_FILE;
}

static bool mark(const folder_swap_t *swap, const char *folder)
{
    char marker[FOLDER_SWAP_MAX_PATH];

    if (!marker_path(swap, marker, folder)) {
        return false;
    }

    FILE *file = fopen(marker, "wb");

    if (file == NULL) {
        return false;
    }

    fprintf(file, "%s\n", swap->rules->note);
    return fclose(file) == 0;
}

static void unmark(const folder_swap_t *swap, const char *folder)
{
    char marker[FOLDER_SWAP_MAX_PATH];

    if (marker_path(swap, marker, folder)) {
        remove(marker);
    }
}

bool folder_swap_init(folder_swap_t *swap,
                      const folder_swap_rules_t *rules,
                      const char *folder,
                      char *error,
                      size_t error_size)
{
    size_t length = strlen(folder);

    /* "assets/" is "assets": tab completion adds the separator. */
    while (length > 1 && (folder[length - 1] == '/' || folder[length - 1] == '\\')) {
        length--;
    }

    if (length + sizeof ".new" > FOLDER_SWAP_MAX_PATH) {
        snprintf(error, error_size, "%s: the path is too long", folder);
        return false;
    }

    swap->rules = rules;
    memcpy(swap->folder, folder, length);
    swap->folder[length] = '\0';
    snprintf(swap->fresh, sizeof swap->fresh, "%s.new", swap->folder);
    snprintf(swap->old, sizeof swap->old, "%s.old", swap->folder);
    return true;
}

/* A run that was stopped part way may have moved the old folder to FOLDER.old and not yet put the new one in its place:
 * it goes back. Or it may have left its mark in the folder itself. */
bool folder_swap_restore(const folder_swap_t *swap, char *error, size_t error_size)
{
    file_kind_t kind = files_kind(swap->folder);
    bool is_free = kind == FILE_KIND_NONE || (kind == FILE_KIND_DIRECTORY && files_directory_is_empty(swap->folder));

    if (is_free && is_marked(swap, swap->old) && swap->rules->is_ours(swap->old)) {
        if (!files_remove_tree(swap->folder) || rename(swap->old, swap->folder) != 0) {
            snprintf(error, error_size, "cannot move %s back to %s", swap->old, swap->folder);
            return false;
        }
    }

    if (files_kind(swap->folder) == FILE_KIND_DIRECTORY) {
        unmark(swap, swap->folder);
    }

    return true;
}

static bool remove_leftover(const char *folder, char *error, size_t error_size)
{
    if (!files_remove_tree(folder)) {
        snprintf(error, error_size, "cannot remove %s, left from an earlier run; please delete it", folder);
        return false;
    }

    return true;
}

/* Clears the way for a work folder: ours goes, an empty one too; anything else is the player's. */
static bool clear_work_folder(const folder_swap_t *swap, const char *folder, char *error, size_t error_size)
{
    file_kind_t kind = files_kind(folder);

    if (kind == FILE_KIND_NONE) {
        return true;
    }

    if (is_marked(swap, folder) || (kind == FILE_KIND_DIRECTORY && files_directory_is_empty(folder))) {
        return remove_leftover(folder, error, error_size);
    }

    snprintf(error, error_size, "%s is in the way: the game needs that name while it extracts; move or rename it",
             folder);
    return false;
}

bool folder_swap_begin(const folder_swap_t *swap, char *error, size_t error_size)
{
    if (!clear_work_folder(swap, swap->fresh, error, error_size)) {
        return false;
    }

    if (files_kind(swap->folder) != FILE_KIND_NONE && !clear_work_folder(swap, swap->old, error, error_size)) {
        return false;
    }

    if (is_marked(swap, swap->old) && !remove_leftover(swap->old, error, error_size)) { /* not needed now, but ours */
        return false;
    }

    if (!files_make_directory(swap->fresh) || !mark(swap, swap->fresh)) {
        files_remove_tree(swap->fresh);
        snprintf(error, error_size, "cannot write %s: cannot make %s", swap->folder, swap->fresh);
        return false;
    }

    return true;
}

bool folder_swap_end(const folder_swap_t *swap, char *error, size_t error_size)
{
    bool had_old = files_kind(swap->folder) != FILE_KIND_NONE;

    if (had_old && (!mark(swap, swap->folder) || rename(swap->folder, swap->old) != 0)) {
        unmark(swap, swap->folder);
        snprintf(error, error_size, "cannot move %s aside", swap->folder);
        folder_swap_cancel(swap);
        return false;
    }

    if (rename(swap->fresh, swap->folder) != 0) {
        snprintf(error, error_size, "cannot rename %s to %s", swap->fresh, swap->folder);

        if (had_old && rename(swap->old, swap->folder) == 0) {
            unmark(swap, swap->folder);
        }

        folder_swap_cancel(swap);
        return false;
    }

    unmark(swap, swap->folder);

    if (had_old) {
        files_remove_tree(swap->old); /* the new one is in place; what is left of the old one goes on the next run */
    }

    return true;
}

void folder_swap_cancel(const folder_swap_t *swap)
{
    files_remove_tree(swap->fresh);
}
