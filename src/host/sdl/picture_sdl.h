/* picture_sdl.h: draws the game's picture as large as it fits, every pixel an equal block, with black around it. */
#ifndef HOST_SDL_PICTURE_SDL_H
#define HOST_SDL_PICTURE_SDL_H

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdint.h>

/* For pictures 320 wide and picture_h high. On failure returns false; SDL_GetError() says why. */
bool picture_sdl_open(SDL_Renderer *renderer, int picture_h);

/* The picture to draw from now on. */
void picture_sdl_set(const uint8_t *pixels, const uint8_t rgb[256][3]);

/* Draws it on the renderer's whole output, however large that is now. Does not present it. */
void picture_sdl_draw(void);

/* Harmless when nothing is open. Call it before the renderer is destroyed. */
void picture_sdl_close(void);

#endif
