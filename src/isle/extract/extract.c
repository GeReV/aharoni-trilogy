#include "isle/extract/extract.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/folder_swap.h"
#include "common/manifest.h"
#include "common/read_file.h"
#include "host/files.h"
#include "isle/extract/blocks.h"
#include "isle/extract/write.h"
#include "isle/render/sheets.h"

assets_owner_t assets_owner(const char *folder)
{
    char path[FOLDER_SWAP_MAX_PATH];
    int length = snprintf(path, sizeof path, "%s/%s", folder, MANIFEST_NAME);
    size_t size = 0;

    if (length < 0 || length >= FOLDER_SWAP_MAX_PATH || files_kind(path) != FILE_KIND_FILE) {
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

static bool is_our_art(const char *folder)
{
    return assets_owner(folder) == ASSETS_OURS;
}

static const folder_swap_rules_t swap_rules = {
    EXTRACT_MARKER, "Dragon Isles' --extract made this folder while it worked; it may be deleted.", is_our_art};

bool assets_restore(const char *folder, char *error, size_t error_size)
{
    folder_swap_t swap;

    return folder_swap_init(&swap, &swap_rules, folder, error, error_size) &&
           folder_swap_restore(&swap, error, error_size);
}

/* The old folder goes with all that is in it. The game's own files may be the player's only copy.
 * MUSIC.MBK does not count: our folders have one too, and it does not come alone. */
static bool check_no_data(const char *out, char *error, size_t error_size)
{
    static const char *const names[] = {"IMAGES.RSC", "IMAGE2.RSC", "EARTH.RSC", "TERA.RSC", "GSMALL.FNT"};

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

bool extract_assets(const char *data_folder, const char *out_dir, bool force, char *error, size_t error_size)
{
    folder_swap_t swap;
    game_data_t data;

    /* Nothing is removed before check_output has had its say. */
    if (!folder_swap_init(&swap, &swap_rules, out_dir, error, error_size) ||
        !folder_swap_restore(&swap, error, error_size) || !check_output(swap.folder, force, error, error_size) ||
        !check_no_data(swap.folder, error, error_size) || !folder_swap_begin(&swap, error, error_size)) {
        return false;
    }

    if (!blocks_load(&data, data_folder, error, error_size)) {
        folder_swap_cancel(&swap);
        return false;
    }

    bool written = write_assets(&data, swap.fresh, error, error_size);
    blocks_free(&data);

    if (!written) {
        folder_swap_cancel(&swap);
        return false;
    }

    return folder_swap_end(&swap, error, error_size);
}
