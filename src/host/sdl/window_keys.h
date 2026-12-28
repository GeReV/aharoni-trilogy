/* window_keys.h: the keys that belong to the window: F11, F12 and Alt+Enter. The game never hears of them. */
#ifndef HOST_SDL_WINDOW_KEYS_H
#define HOST_SDL_WINDOW_KEYS_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#include "host/host.h"

typedef enum window_action {
    WINDOW_NOTHING,
    WINDOW_FULL_SCREEN, /* switch it on or off */
    WINDOW_NEXT_SIZE
} window_action_t;

/* All zero at first. SDL_SCANCODE_UNKNOWN, which is 0: no such key. */
typedef struct window_keys {
    SDL_Scancode alt_held_back; /* an Alt that went down, of which the game does not know yet: Enter may follow */
    SDL_Scancode alt_dropped;   /* one that belonged to Alt+Enter: the game does not hear of its release either */
    SDL_Scancode enter_dropped;
} window_keys_t;

/* What a key that goes down or up does to the window. Fills events with those that the game gets, in order; count is
 * 0 to 2. alt_is_down: some Alt is down now. No repeats. */
window_action_t window_keys_take(window_keys_t *keys,
                                 SDL_Scancode code,
                                 bool down,
                                 bool alt_is_down,
                                 host_event_t events[2],
                                 int *count);

#endif
