/* viewer.h: shows the islands and the pictures. */
#ifndef ISLE_VIEWER_VIEWER_H
#define ISLE_VIEWER_VIEWER_H

#include <stdbool.h>

#include "isle/render/assets.h"

/* Starts at an island, 1 to 10, and returns when the user has had enough. The host has started. False after telling the user
 * why, if there is not enough memory. */
bool viewer_run(const assets_t *assets, int island);

#endif
