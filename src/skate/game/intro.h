/* intro.h: the intro: a still, a scroll down the intro's map with the credits timed to the music, then a building of
 * tiles that bursts and crumbles away. */
#ifndef SKATE_GAME_INTRO_H
#define SKATE_GAME_INTRO_H

#include "skate/game/game.h"

/* The scenes' objects as the program starts. scn_Obj, SKATE SCENES */
void intro_init_objects(game_t *g);

/* scn_PlayIntro, SKATE 19c7:0850 */
void intro_play(game_t *g);

#endif
