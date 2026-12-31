#include "superkof/extract/extract.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/folder_swap.h"
#include "common/manifest.h"
#include "common/sha256.h"
#include "host/files.h"
#include "superkof/extract/rsc.h"
#include "superkof/extract/write.h"
#include "superkof/render/assets.h"

static bool has_manifest(const char *folder)
{
    char path[FOLDER_SWAP_MAX_PATH];
    int length = snprintf(path, sizeof path, "%s/%s", folder, MANIFEST_NAME);

    return length > 0 && length < FOLDER_SWAP_MAX_PATH && files_kind(path) == FILE_KIND_FILE;
}

art_owner_t assets_owner(const char *folder)
{
    return art_manifest_owner(folder, MANIFEST_GAME, true);
}

/* check_output of the former tools/extract_assets. */
static bool check_output(const char *out, bool force, char *error, size_t error_size)
{
    switch (files_kind(out)) {
    case FILE_KIND_NONE:
        return true;
    case FILE_KIND_FILE:
        snprintf(error, error_size, "%s exists and is not a folder", out);
        return false;
    case FILE_KIND_DIRECTORY:
        break;
    }
    if (files_directory_is_empty(out)) {
        return true;
    }
    switch (assets_owner(out)) {
    case ART_NONE:
        snprintf(error, error_size, "%s is not an assets folder (it has no %s); choose another folder", out,
                 MANIFEST_NAME);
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

static const folder_swap_rules_t swap_rules = {
    EXTRACT_MARKER, "superkof --extract made this folder while it worked; it may be deleted.", has_manifest};

bool assets_restore(const char *folder, char *error, size_t error_size)
{
    folder_swap_t swap;

    return folder_swap_init(&swap, &swap_rules, folder, error, error_size) &&
           folder_swap_restore(&swap, error, error_size);
}

static const char *file_name(const char *path)
{
    const char *name = path;

    for (const char *c = path; *c != '\0'; c++) {
        if (*c == '/' || *c == '\\' || *c == ':') {
            name = c + 1;
        }
    }

    return name;
}

/* The old folder goes with all that is in it. The game's own file may be the player's only copy, and may have another
 * name: rsc_name is that of the file being read. */
static bool check_no_rsc(const char *out, const char *rsc_name, char *error, size_t error_size)
{
    const char *names[2];

    names[0] = "MONKEY.RSC";
    names[1] = rsc_name;

    if (files_kind(out) == FILE_KIND_NONE) {
        return true;
    }

    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        if (files_tree_may_have(out, names[i])) {
            snprintf(error, error_size,
                     "%s cannot be replaced: the game's own file (%s) is in it, or part of it cannot be read; move it "
                     "out first",
                     out, names[i]);
            return false;
        }
    }

    return true;
}

static bool extract_named(const uint8_t *data,
                          size_t size,
                          const char *rsc_name,
                          const char *out_dir,
                          bool force,
                          char *error,
                          size_t error_size)
{
    folder_swap_t swap;

    /* Nothing is removed before check_output has had its say. */
    if (!folder_swap_init(&swap, &swap_rules, out_dir, error, error_size) ||
        !folder_swap_restore(&swap, error, error_size) || !check_output(swap.folder, force, error, error_size) ||
        !check_no_rsc(swap.folder, rsc_name, error, error_size) || !folder_swap_begin(&swap, error, error_size)) {
        return false;
    }

    rsc_t rsc;
    rsc.data = data;
    rsc.size = size;
    rsc.error = error;
    rsc.error_size = error_size;
    rsc.failed = false;

    if (!write_assets(&rsc, swap.fresh)) {
        folder_swap_cancel(&swap);
        return false;
    }

    return folder_swap_end(&swap, error, error_size);
}

bool extract_assets_from(const uint8_t *data,
                         size_t size,
                         const char *out_dir,
                         bool force,
                         char *error,
                         size_t error_size)
{
    return extract_named(data, size, "MONKEY.RSC", out_dir, force, error, error_size);
}

static uint8_t *read_whole(const char *path, size_t *size, char *error, size_t error_size)
{
    FILE *file = fopen(path, "rb");

    if (file == NULL) {
        snprintf(error, error_size, "cannot read %s: %s", path, strerror(errno));
        return NULL;
    }
    uint8_t *data = NULL;
    size_t used = 0, room = 0;
    for (;;) {
        if (used == room) {
            room = room == 0 ? 65536 : room * 2;
            uint8_t *bigger = realloc(data, room);
            if (bigger == NULL) {
                free(data);
                fclose(file);
                snprintf(error, error_size, "cannot read %s: not enough memory", path);
                return NULL;
            }
            data = bigger;
        }
        size_t got = fread(data + used, 1, room - used, file);
        used += got;
        if (got == 0) {
            break;
        }
    }
    bool failed = ferror(file) != 0;
    fclose(file);
    if (failed) {
        free(data);
        snprintf(error, error_size, "cannot read %s", path);
        return NULL;
    }
    *size = used;
    return data;
}

bool extract_assets(const char *rsc_path, const char *out_dir, bool force, char *error, size_t error_size)
{
    size_t size = 0;
    uint8_t *data = read_whole(rsc_path, &size, error, error_size);

    if (data == NULL) {
        return false;
    }
    uint8_t digest[32];
    char hex[65];
    sha256(data, size, digest);
    sha256_hex(digest, hex);
    if (strcmp(hex, EXTRACT_RSC_SHA256) != 0) {
        snprintf(error, error_size, "%s is not the MONKEY.RSC this game knows: sha256 %s, expected %s", rsc_path, hex,
                 EXTRACT_RSC_SHA256);
        free(data);
        return false;
    }
    bool ok = extract_named(data, size, file_name(rsc_path), out_dir, force, error, error_size);
    free(data);
    return ok;
}
