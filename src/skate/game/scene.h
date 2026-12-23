/* scene.h: a level's picture: the map, the actors by layer, the dust, the skater and the message line. And what every
 * scene that moves records and draws its pictures with. */
#ifndef SKATE_GAME_SCENE_H
#define SKATE_GAME_SCENE_H

#include "skate/game/game.h"

/* Turns to the other page and records the level as it is now. What is added to the picture before scene_finish comes on
 * top. The dust and the message then age, as the original has them do while it draws. scr_RenderFrame,
 * SKATE 1000:04b3 */
picture_t *scene_record(game_t *g);

/* Sprites that are not loaded are left out. */
void scene_add_sprite(const game_t *g, picture_t *p, uint32_t id, int x, int y, int sprite);
void scene_add_behind(const game_t *g,
                      picture_t *p,
                      uint32_t id,
                      int x,
                      int y,
                      int sprite,
                      int divisor_x,
                      int divisor_y);

/* The picture is complete: draws it on the page that is drawn on. */
void scene_finish(game_t *g);

/* scr_RenderAndShow, SKATE 1000:0767 */
void scene_render_and_show(game_t *g);

/* For 20 frames. msg_Show, SKATE 1000:0726 */
void scene_show_message(game_t *g, const uint8_t *text, int y);

#endif
