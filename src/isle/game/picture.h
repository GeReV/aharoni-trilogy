/* picture.h: the picture of the island: the map, what stands on it, the dragons and the pointer; and the small map. */
#ifndef ISLE_GAME_PICTURE_H
#define ISLE_GAME_PICTURE_H

#include "isle/game/game.h"

/* The ground in view. vga_DrawMap */
void picture_draw_map(game_t *g);

/* Objects and dragons. eng_DrawAll, ISLE 1f50:1736 */
void picture_draw(game_t *g);

/* DrawPointer, ISLE 1000:0d50 */
void picture_draw_pointer(game_t *g);

/* eng_AnimateTiles */
void picture_animate_tiles(game_t *g);

/* The view and the player's dragon go to an object. CentreViewOn, ISLE 1000:0d98 */
void picture_center_on(game_t *g, int number);

/* By its middle; so many pixels for a cell. eng_DrawSmallMap */
void picture_small_map(game_t *g, int x, int y, int scale, bool border);

#endif
