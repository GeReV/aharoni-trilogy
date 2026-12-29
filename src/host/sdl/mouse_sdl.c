#include "host/sdl/mouse_sdl.h"

#include "host/sdl/scaling.h"

enum {
    MOTION_PER_PIXEL = 2
};

static SDL_Window *mouse_window;
static int lines;
static bool full_screen;
static bool has_focus;

static host_mouse_mode_t mode;
static float moved_x, moved_y; /* since the last question, in the window's units */
static int place_x, place_y; /* in the picture */
static bool over_picture;

/* Sets all that the system knows of the mouse from what is asked for. */
static void apply(void)
{
    bool held = mode == HOST_MOUSE_MOTION && has_focus;
    bool visible = !full_screen && !(mode == HOST_MOUSE_PLACE && over_picture);

    if (SDL_GetWindowRelativeMouseMode(mouse_window) != held) {
        SDL_SetWindowRelativeMouseMode(mouse_window, held);
    }

    if (visible) {
        SDL_ShowCursor();
    } else {
        SDL_HideCursor();
    }
}

static picture_fit_t fit_of_window(float *density)
{
    int window_w, window_h, w, h;

    SDL_GetWindowSize(mouse_window, &window_w, &window_h);
    SDL_GetWindowSizeInPixels(mouse_window, &w, &h);
    *density = window_w > 0 ? (float)w / (float)window_w : 1.0f;
    return scaling_fit(w, h, lines);
}

static void set_place(float x, float y)
{
    float density;
    picture_fit_t fit = fit_of_window(&density);

    over_picture =
        scaling_to_picture(&fit, lines, (int)SDL_floorf(x * density), (int)SDL_floorf(y * density), &place_x, &place_y);
    apply();
}

static void go_to_middle(void)
{
    float density;
    picture_fit_t fit = fit_of_window(&density);

    place_x = SHOWN_W / 2;
    place_y = lines / 2;
    over_picture = true;
    SDL_WarpMouseInWindow(mouse_window, ((float)fit.x + (float)fit.w / 2.0f) / density,
                          ((float)fit.y + (float)fit.h / 2.0f) / density);
}

void mouse_sdl_open(SDL_Window *window, int picture_h)
{
    mouse_window = window;
    lines = picture_h;
    mode = HOST_MOUSE_OFF;
    full_screen = false;
    has_focus = true;
    moved_x = moved_y = 0.0f;
    apply();
}

void mouse_sdl_close(void)
{
    if (mouse_window != NULL) {
        mode = HOST_MOUSE_OFF;
        apply();
        mouse_window = NULL;
    }
}

void mouse_sdl_set_full_screen(bool is_full_screen)
{
    full_screen = is_full_screen;
    apply();
}

bool host_has_mouse(void)
{
    return SDL_HasMouse();
}

void host_set_mouse_mode(host_mouse_mode_t new_mode)
{
    if (new_mode == mode) {
        return;
    }

    mode = new_mode;
    moved_x = moved_y = 0.0f;
    SDL_FlushEvent(SDL_EVENT_MOUSE_MOTION); /* what waits was meant for the mode before */

    if (mode != HOST_MOUSE_PLACE) {
        apply();
        return;
    }

    over_picture = true;
    apply(); /* a held mouse cannot be put anywhere */
    go_to_middle();
}

void host_take_mouse_motion(int *dx, int *dy)
{
    float density;
    picture_fit_t fit = fit_of_window(&density);
    float step = (float)fit.w / ((float)(SHOWN_W * MOTION_PER_PIXEL) * density);

    *dx = (int)(moved_x / step);
    *dy = (int)(moved_y / step);
    moved_x -= (float)*dx * step;
    moved_y -= (float)*dy * step;
}

void host_mouse_place(int *x, int *y)
{
    *x = place_x;
    *y = place_y;
}

static void take_focus(bool gained)
{
    has_focus = gained;
    moved_x = moved_y = 0.0f;
    apply();
}

static void take_motion(const SDL_MouseMotionEvent *motion)
{
    if (mode == HOST_MOUSE_MOTION) {
        moved_x += motion->xrel;
        moved_y += motion->yrel;
    } else if (mode == HOST_MOUSE_PLACE) {
        set_place(motion->x, motion->y);
    }
}

static bool take_button(const SDL_MouseButtonEvent *button, host_event_t *event)
{
    if (mode == HOST_MOUSE_OFF || (button->button != SDL_BUTTON_LEFT && button->button != SDL_BUTTON_RIGHT)) {
        return false;
    }

    if (mode == HOST_MOUSE_PLACE) {
        set_place(button->x, button->y);
    }

    event->type = button->down ? HOST_EVENT_BUTTON_DOWN : HOST_EVENT_BUTTON_UP;
    event->scan_code = 0;
    event->button = button->button == SDL_BUTTON_LEFT ? HOST_BUTTON_LEFT : HOST_BUTTON_RIGHT;
    event->x = (int16_t)place_x;
    event->y = (int16_t)place_y;
    return true;
}

bool mouse_sdl_take(const SDL_Event *sdl_event, host_event_t *event)
{
    switch (sdl_event->type) {
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        take_focus(true);
        return false;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        take_focus(false);
        return false;
    case SDL_EVENT_MOUSE_MOTION:
        take_motion(&sdl_event->motion);
        return false;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        return take_button(&sdl_event->button, event);
    default:
        return false;
    }
}
