#include "host/sdl/window_keys.h"

#include "host/sdl/scan_codes.h"

static void tell(SDL_Scancode code, bool down, host_event_t events[2], int *count)
{
    uint8_t scan_code = scan_code_from_sdl(code);

    if (scan_code == 0) {
        return;
    }

    events[*count].type = down ? HOST_EVENT_KEY_DOWN : HOST_EVENT_KEY_UP;
    events[*count].scan_code = scan_code;
    (*count)++;
}

static void tell_held_back(window_keys_t *keys, host_event_t events[2], int *count)
{
    if (keys->alt_held_back != SDL_SCANCODE_UNKNOWN) {
        tell(keys->alt_held_back, true, events, count);
        keys->alt_held_back = SDL_SCANCODE_UNKNOWN;
    }
}

static window_action_t
key_down(window_keys_t *keys, SDL_Scancode code, bool alt_is_down, host_event_t events[2], int *count)
{
    if (code == SDL_SCANCODE_F11) {
        return WINDOW_FULL_SCREEN;
    }

    if (code == SDL_SCANCODE_F12) {
        return WINDOW_NEXT_SIZE;
    }

    if ((code == SDL_SCANCODE_RETURN || code == SDL_SCANCODE_KP_ENTER) && alt_is_down) {
        if (keys->alt_held_back != SDL_SCANCODE_UNKNOWN) {
            keys->alt_dropped = keys->alt_held_back;
            keys->alt_held_back = SDL_SCANCODE_UNKNOWN;
        }

        keys->enter_dropped = code;
        return WINDOW_FULL_SCREEN;
    }

    /* A key that goes down again was released, even if nobody said so. */
    if (code == keys->alt_dropped) {
        keys->alt_dropped = SDL_SCANCODE_UNKNOWN;
    }

    if (code == keys->enter_dropped) {
        keys->enter_dropped = SDL_SCANCODE_UNKNOWN;
    }

    tell_held_back(keys, events, count);

    if (code == SDL_SCANCODE_LALT || code == SDL_SCANCODE_RALT) {
        keys->alt_held_back = code;
        return WINDOW_NOTHING;
    }

    tell(code, true, events, count);
    return WINDOW_NOTHING;
}

static void key_up(window_keys_t *keys, SDL_Scancode code, host_event_t events[2], int *count)
{
    if (code == keys->alt_dropped) {
        keys->alt_dropped = SDL_SCANCODE_UNKNOWN;
        return;
    }

    if (code == keys->enter_dropped) {
        keys->enter_dropped = SDL_SCANCODE_UNKNOWN;
        return;
    }

    if (code == keys->alt_held_back) {
        tell_held_back(keys, events, count);
    }

    tell(code, false, events, count);
}

window_action_t window_keys_take(window_keys_t *keys,
                                 SDL_Scancode code,
                                 bool down,
                                 bool alt_is_down,
                                 host_event_t events[2],
                                 int *count)
{
    *count = 0;

    if (down) {
        return key_down(keys, code, alt_is_down, events, count);
    }

    key_up(keys, code, events, count);
    return WINDOW_NOTHING;
}
