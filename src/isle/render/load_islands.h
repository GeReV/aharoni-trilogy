/* load_islands.h: the part of assets_load that reads the islands. Only assets.c needs it. */
#ifndef ISLE_RENDER_LOAD_ISLANDS_H
#define ISLE_RENDER_LOAD_ISLANDS_H

#include <stdbool.h>

#include "common/manifest.h"
#include "isle/render/island.h"

/* Both return false after recording the problem. */

/* Fills islands[ISLAND_COUNT] from the manifest's list and the files it names. */
bool load_islands(const manifest_t *manifest, const cJSON *root, int tile_count, island_t *islands);

/* A list of exactly count whole numbers from min to max. "field" is its full name. */
bool load_numbers(const manifest_t *manifest,
                  const cJSON *list,
                  const char *field,
                  int count,
                  int min,
                  int max,
                  int *numbers);

#endif
