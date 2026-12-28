/* extract.h: turns the player's IMAGES.RSC, IMAGE2.RSC, EARTH.RSC, TERA.RSC, GSMALL.FNT and MUSIC.MBK into the assets
 * folder the game loads. */
#ifndef ISLE_EXTRACT_EXTRACT_H
#define ISLE_EXTRACT_EXTRACT_H

#include <stdbool.h>
#include <stddef.h>

/* The file that marks <out>.new and <out>.old as made by the extractor, so they may be removed or moved back. */
#define EXTRACT_MARKER "isle.tmp"

/* The games' folders have the same name, and a player may put two games in one place. */
typedef enum assets_owner {
    ASSETS_NONE, /* no folder, or none with a manifest */
    ASSETS_OURS,
    ASSETS_OTHER,
    ASSETS_UNREADABLE /* a manifest that is not JSON */
} assets_owner_t;

assets_owner_t assets_owner(const char *folder);

/* If an extraction into folder was interrupted while the folder was moved aside, moves it back. Does nothing otherwise. */
bool assets_restore(const char *folder, char *error, size_t error_size);

/* Reads the files in data_folder and writes the assets folder out_dir. Our own assets folder is replaced only with
 * force, any other folder with something in it never, nor one with the
 * game's own files in it. On failure fills error and leaves no new files behind. */
bool extract_assets(const char *data_folder, const char *out_dir, bool force, char *error, size_t error_size);

#endif
