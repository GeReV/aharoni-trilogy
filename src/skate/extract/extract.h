/* extract.h: turns the player's DATA1.RSC to DATA3.RSC, SONG.MBK and SPEAKER.MUS into the assets folder the game loads. */
#ifndef SKATE_EXTRACT_EXTRACT_H
#define SKATE_EXTRACT_EXTRACT_H

#include <stdbool.h>
#include <stddef.h>

#include "common/art_folder.h"

/* The file that marks <out>.new and <out>.old as made by the extractor, so they may be removed or moved back. */
#define EXTRACT_MARKER "skate.tmp"

/* What src/common/art_folder.h has to know of this game. */
extern const art_source_t art_source;

/* Its functions, for this game's art. */
art_owner_t assets_owner(const char *folder);
bool assets_restore(const char *folder, char *error, size_t error_size);
bool extract_assets(const char *data_folder, const char *out_dir, bool force, char *error, size_t error_size);

#endif
