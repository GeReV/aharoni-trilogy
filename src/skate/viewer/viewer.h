/* viewer.h: shows the maps and the sprites. */
#ifndef SKATE_VIEWER_VIEWER_H
#define SKATE_VIEWER_VIEWER_H

#include "skate/render/assets.h"

/* Starts at a map (0 to 7: the levels, MAP_INTRO) and returns when the user has had enough. The host has started. */
void viewer_run(const assets_t *assets, int map);

#endif
