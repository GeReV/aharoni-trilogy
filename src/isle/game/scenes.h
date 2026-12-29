/* scenes.h: the full-screen scenes. Each paints on the hidden page and lets it run in over the shown one; PAGE_CLEAN keeps
 * a copy of the backdrop, from which what moves is wiped. */
#ifndef ISLE_GAME_SCENES_H
#define ISLE_GAME_SCENES_H

#include "isle/game/game.h"

/* The numbers of the speaker's tunes and of the AdLib's tracks. */
enum {
    TRACK_TITLE = 0,
    TRACK_NEW_GAME = 2,
    TRACK_SAIL = 3,
    TRACK_SCORES = 4,
    TUNE_TITLE = 1,
    TUNE_SAIL = 2,
    TUNE_SCORES = 3
};

/* Rows of STORY_WIDTH characters round the middle of the screen; y is the middle of them all. scr_DrawStory,
 * ISLE 1c2a:0000 */
void scene_draw_story(game_t *g, int y, int story);

/* scr_DrawCloudScene, ISLE 1c2a:00cf */
void scene_draw_clouds(game_t *g);

/* A box with an ornament at each corner. scr_DrawWindow, ISLE 1c2a:08d6 */
void scene_draw_window(game_t *g, int x1, int y1, int x2, int y2);

/* A black page runs in. scr_ClearScreen, ISLE 1c2a:035f */
void scene_clear(game_t *g);

/* Ships cross the sea: under a story, or, with story 0, under four lines about the invasion. wait_first: only when the
 * player is ready. scr_SailScene, ISLE 1c2a:0465 */
void scene_sail(game_t *g, int ships, int story, bool wait_first);

/* scr_ShowCredits, ISLE 1c2a:071d */
void scene_credits(game_t *g);

/* The way to an island. scr_ShowIslandIntro, ISLE 1c2a:088c */
void scene_island_intro(game_t *g, int island, bool wait_first);

/* The table of best scores. scr_ShowHistory, ISLE 1c2a:0bfb */
void scene_history(game_t *g);

/* scr_TitleScene, ISLE 1c2a:0cd2 */
void scene_title(game_t *g);

/* A story over the clouds, and the dragon before it. scr_ShowEnding, ISLE 1c2a:0fe5 */
void scene_ending(game_t *g, int tune, int story);

#endif
