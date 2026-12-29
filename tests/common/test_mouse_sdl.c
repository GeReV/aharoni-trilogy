/* The mouse of src/host/sdl/mouse_sdl.c, on SDL's dummy display. */
#include <SDL3/SDL.h>
#include <stdlib.h>

#include "host/host.h"
#include "host/sdl/mouse_sdl.h"
#include "tests/common/check.h"

enum {
    LINES = 240,
    BORDER = 30 /* on the left and the right of a picture of three times its size */
};

static SDL_Window *window;

static void open_mouse(void)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "%s\n", SDL_GetError());
        exit(1);
    }

    window = SDL_CreateWindow("Test", 960 + 2 * BORDER, 720, 0);
    mouse_sdl_open(window, LINES);
}

static void close_mouse(void)
{
    mouse_sdl_close();
    SDL_DestroyWindow(window);
    SDL_Quit();
}

static bool take_motion_event(float x, float y, float dx, float dy)
{
    SDL_Event sdl_event;
    host_event_t event;

    SDL_zero(sdl_event);
    sdl_event.type = SDL_EVENT_MOUSE_MOTION;
    sdl_event.motion.x = x;
    sdl_event.motion.y = y;
    sdl_event.motion.xrel = dx;
    sdl_event.motion.yrel = dy;
    return mouse_sdl_take(&sdl_event, &event);
}

static bool take_button(int button, bool down, float x, float y, host_event_t *event)
{
    SDL_Event sdl_event;

    SDL_zero(sdl_event);
    sdl_event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    sdl_event.button.button = (Uint8)button;
    sdl_event.button.down = down;
    sdl_event.button.x = x;
    sdl_event.button.y = y;
    return mouse_sdl_take(&sdl_event, event);
}

static void take_focus(bool gained)
{
    SDL_Event sdl_event;
    host_event_t event;

    SDL_zero(sdl_event);
    sdl_event.type = gained ? SDL_EVENT_WINDOW_FOCUS_GAINED : SDL_EVENT_WINDOW_FOCUS_LOST;
    CHECK(!mouse_sdl_take(&sdl_event, &event));
}

static bool is_at(int x, int y)
{
    int place_x, place_y;

    host_mouse_place(&place_x, &place_y);
    return place_x == x && place_y == y;
}

static bool has_moved(int x, int y)
{
    int dx, dy;

    host_take_mouse_motion(&dx, &dy);
    return dx == x && dy == y;
}

static void test_off(void)
{
    host_event_t event;

    open_mouse();
    CHECK(!take_button(SDL_BUTTON_LEFT, true, 100, 100, &event));
    CHECK(!take_motion_event(100, 100, 5, 5));
    CHECK(has_moved(0, 0));
    CHECK(SDL_CursorVisible());
    close_mouse();
}

static void test_place(void)
{
    host_event_t event;

    open_mouse();
    host_set_mouse_mode(HOST_MOUSE_PLACE);
    CHECK(is_at(160, 120));
    CHECK(!take_motion_event(BORDER, 0, 1, 1));
    CHECK(is_at(0, 0));
    CHECK(!SDL_CursorVisible());
    take_motion_event(BORDER + 3 * 100 + 2, 3 * 50 + 2, 1, 1);
    CHECK(is_at(100, 50));
    take_motion_event(BORDER + 960 + 5, 719, 1, 1); /* beside the picture */
    CHECK(is_at(319, 239));
    CHECK(SDL_CursorVisible());
    take_motion_event(2, 300, 1, 1);
    CHECK(is_at(0, 100));

    CHECK(take_button(SDL_BUTTON_LEFT, true, BORDER + 3 * 7, 3 * 9, &event));
    CHECK(event.type == HOST_EVENT_BUTTON_DOWN && event.button == HOST_BUTTON_LEFT && event.x == 7 && event.y == 9);
    CHECK(is_at(7, 9));
    CHECK(take_button(SDL_BUTTON_RIGHT, false, BORDER, 0, &event));
    CHECK(event.type == HOST_EVENT_BUTTON_UP && event.button == HOST_BUTTON_RIGHT);
    CHECK(!take_button(SDL_BUTTON_MIDDLE, true, BORDER, 0, &event));

    host_set_mouse_mode(HOST_MOUSE_PLACE); /* no change: it stays */
    CHECK(is_at(0, 0));
    host_set_mouse_mode(HOST_MOUSE_OFF);
    CHECK(SDL_CursorVisible());
    close_mouse();
}

static void test_motion(void)
{
    open_mouse();
    host_set_mouse_mode(HOST_MOUSE_MOTION);
    CHECK(SDL_GetWindowRelativeMouseMode(window));

    /* three of the window's pixels are one of the picture's */
    take_motion_event(0, 0, 5, -2);
    take_motion_event(0, 0, 4, -7);
    CHECK(has_moved(6, -6));
    CHECK(has_moved(0, 0));

    for (int i = 0; i < 2; i++) {
        take_motion_event(0, 0, 0.5f, -0.5f);
        CHECK(has_moved(0, 0));
    }

    take_motion_event(0, 0, 0.5f, -0.5f);
    CHECK(has_moved(1, -1));

    take_motion_event(0, 0, 50, 50);
    host_set_mouse_mode(HOST_MOUSE_PLACE);
    CHECK(!SDL_GetWindowRelativeMouseMode(window));
    host_set_mouse_mode(HOST_MOUSE_MOTION);
    CHECK(has_moved(0, 0));
    close_mouse();
}

/* The same way over the picture counts the same, however large the window is. */
static void test_motion_in_any_size(void)
{
    static const int factors[] = {1, 2, 3, 4, 6};

    for (size_t i = 0; i < sizeof factors / sizeof factors[0]; i++) {
        int factor = factors[i];

        open_mouse();
        CHECK(SDL_SetWindowSize(window, 320 * factor + 2 * BORDER, 240 * factor));
        CHECK(SDL_SyncWindow(window));
        host_set_mouse_mode(HOST_MOUSE_MOTION);
        take_motion_event(0, 0, (float)(50 * factor), (float)(-20 * factor));
        CHECK(has_moved(100, -40));
        close_mouse();
    }
}

static void test_focus(void)
{
    open_mouse();
    host_set_mouse_mode(HOST_MOUSE_MOTION);
    take_motion_event(0, 0, 9, 9);
    take_focus(false);
    CHECK(!SDL_GetWindowRelativeMouseMode(window));
    CHECK(has_moved(0, 0));
    take_focus(true);
    CHECK(SDL_GetWindowRelativeMouseMode(window));

    /* the mode is asked for while another window has the focus */
    host_set_mouse_mode(HOST_MOUSE_OFF);
    take_focus(false);
    host_set_mouse_mode(HOST_MOUSE_MOTION);
    CHECK(!SDL_GetWindowRelativeMouseMode(window));
    take_focus(true);
    CHECK(SDL_GetWindowRelativeMouseMode(window));

    mouse_sdl_close();
    CHECK(!SDL_GetWindowRelativeMouseMode(window));
    SDL_DestroyWindow(window);
    SDL_Quit();
}

static void test_full_screen(void)
{
    open_mouse();
    mouse_sdl_set_full_screen(true);
    CHECK(!SDL_CursorVisible());
    host_set_mouse_mode(HOST_MOUSE_PLACE);
    take_motion_event(2, 300, 1, 1);
    CHECK(!SDL_CursorVisible());
    host_set_mouse_mode(HOST_MOUSE_OFF);
    mouse_sdl_set_full_screen(false);
    CHECK(SDL_CursorVisible());
    close_mouse();
}

int main(void)
{
    test_off();
    test_place();
    test_motion();
    test_motion_in_any_size();
    test_focus();
    test_full_screen();
    return check_result();
}
