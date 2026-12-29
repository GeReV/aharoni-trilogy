/* mouse_sdl.h: the mouse, for programs that ask for it (host.h). */
#ifndef HOST_SDL_MOUSE_SDL_H
#define HOST_SDL_MOUSE_SDL_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#include "host/host.h"

/* For a picture 320 wide and picture_h high, as large in the window as scaling_fit makes it. */
void mouse_sdl_open(SDL_Window *window, int picture_h);

/* Lets the mouse go. Harmless when nothing is open. Call it before the window is destroyed. */
void mouse_sdl_close(void);

/* The system's pointer is never seen on the full screen. */
void mouse_sdl_set_full_screen(bool full_screen);

/* Looks at any event. True if it gives the program one. */
bool mouse_sdl_take(const SDL_Event *sdl_event, host_event_t *event);

#endif
