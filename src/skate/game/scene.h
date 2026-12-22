/* scene.h: a level's picture: the map, the actors by layer, the dust, the skater and the message line. */
#ifndef SKATE_GAME_SCENE_H
#define SKATE_GAME_SCENE_H

#include "skate/game/game.h"

/* Draws on the other page. scr_RenderFrame, SKATE 1000:04b3 */
void scene_render(game_t *g);

/* scr_RenderAndShow, SKATE 1000:0767 */
void scene_render_and_show(game_t *g);

/* For 20 frames. msg_Show, SKATE 1000:0726 */
void scene_show_message(game_t *g, const uint8_t *text, int y);

#endif
