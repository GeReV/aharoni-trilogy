/* The window of src/host/sdl/host_sdl.c, on SDL's dummy display of 1024x768: a window of 3x is the largest there. */
#include <SDL3/SDL.h>
#include <stdlib.h>

#include "host/host.h"
#include "tests/common/check.h"

enum {
    WIDTH = 320,
    LINES = 200,
    TITLE_BAR = 40, /* what must be free above the picture */
    SCAN_A = 30
};

const host_program_t host_program = {"test", "Test"};

static uint8_t picture[WIDTH * LINES];
static uint8_t rgb[256][3];

static SDL_Window *the_window(void)
{
    int count = 0;
    SDL_Window **windows = SDL_GetWindows(&count);
    SDL_Window *window = count == 1 ? windows[0] : NULL;

    SDL_free((void *)windows);

    if (window == NULL) {
        fprintf(stderr, "there are %d windows\n", count);
        exit(1);
    }

    return window;
}

static bool take(const char *option, const char *value)
{
    char program[] = "test", option_text[32], value_text[32];
    char *argv[] = {program, option_text, value_text, NULL};
    int argc = value != NULL ? 3 : 2, i = 1;

    snprintf(option_text, sizeof option_text, "%s", option);
    snprintf(value_text, sizeof value_text, "%s", value != NULL ? value : "");
    return host_take_option(argc, argv, &i) && i == argc - 1;
}

static void open_window(void)
{
    char error[200] = "";

    /* each time: SDL_Quit forgets them */
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");

    if (!host_init("Test", error, sizeof error)) {
        fprintf(stderr, "%s\n", error);
        exit(1);
    }
}

static bool has_size(int factor)
{
    int w, h;

    SDL_SyncWindow(the_window());
    SDL_GetWindowSizeInPixels(the_window(), &w, &h);

    if (w != 320 * factor || h != 240 * factor) {
        fprintf(stderr, "the window is %dx%d\n", w, h);
        return false;
    }

    return true;
}

static bool is_full_screen(void)
{
    SDL_SyncWindow(the_window());
    return (SDL_GetWindowFlags(the_window()) & SDL_WINDOW_FULLSCREEN) != 0;
}

static void push_key(SDL_Scancode code, bool down, SDL_Keymod mod)
{
    SDL_Event event;

    SDL_zero(event);
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = code;
    event.key.down = down;
    event.key.mod = mod;
    SDL_PushEvent(&event);
}

/* Takes all that waits; returns how many events the game got. */
static int poll_all(void)
{
    host_event_t event;
    int count = 0;

    while (host_poll_event(&event)) {
        count++;
    }

    return count;
}

static void press(SDL_Scancode code, SDL_Keymod mod)
{
    push_key(code, true, mod);
    push_key(code, false, mod);
    CHECK(poll_all() == 0);
    CHECK(poll_all() == 0); /* what the window itself then told comes with the next poll */
}

/* Is the picture, which is all white, in the middle of the window? */
static bool shows_picture(void)
{
    SDL_Surface *seen = SDL_RenderReadPixels(SDL_GetRenderer(the_window()), NULL);
    uint8_t r = 0, g = 0, b = 0, a = 0;

    if (seen != NULL) {
        SDL_ReadSurfacePixel(seen, seen->w / 2, seen->h / 2, &r, &g, &b, &a);
        SDL_DestroySurface(seen);
    }

    return r == 255 && g == 255 && b == 255;
}

static void test_options(void)
{
    CHECK(!take("--scale", NULL));
    CHECK(!take("--scale", "0"));
    CHECK(!take("--scale", "21"));
    CHECK(!take("--scale", "2x"));
    CHECK(!take("--original", NULL));
    CHECK_STR_CONTAINS(host_option_help(), "--scale N");
    CHECK_STR_CONTAINS(host_option_help(), "--fullscreen");
}

static void test_sizes(void)
{
    open_window();
    CHECK(has_size(3));
    host_shutdown();

    CHECK(take("--scale", "9"));
    open_window();
    CHECK(has_size(3));
    host_shutdown();

    CHECK(take("--scale", "2"));
    open_window();
    CHECK(has_size(2));
    press(SDL_SCANCODE_F12, SDL_KMOD_NONE);
    CHECK(has_size(3));
    press(SDL_SCANCODE_F12, SDL_KMOD_NONE);
    CHECK(has_size(2));

    SDL_SetWindowSize(the_window(), 777, 555); /* as if dragged: 2x is shown there */
    press(SDL_SCANCODE_F12, SDL_KMOD_NONE);
    CHECK(has_size(3));
    host_shutdown();
}

/* The title bar is above the place that SDL gives, and must be on the display too. */
static bool is_on_display(void)
{
    SDL_Rect usable;
    int x, y, w, h;

    SDL_SyncWindow(the_window());
    SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(the_window()), &usable);
    SDL_GetWindowPosition(the_window(), &x, &y);
    SDL_GetWindowSize(the_window(), &w, &h);

    if (x < usable.x || y < usable.y + TITLE_BAR || x + w > usable.x + usable.w || y + h > usable.y + usable.h) {
        fprintf(stderr, "the window is at %d, %d\n", x, y);
        return false;
    }

    return true;
}

static void test_places(void)
{
    int x, y;

    CHECK(take("--scale", "3")); /* leaves 48 of the display's height */
    open_window();
    CHECK(is_on_display());
    host_shutdown();

    CHECK(take("--scale", "2"));
    open_window();
    SDL_SetWindowPosition(the_window(), 50, 45);
    press(SDL_SCANCODE_F12, SDL_KMOD_NONE); /* 3x fits there: it stays */
    SDL_GetWindowPosition(the_window(), &x, &y);
    CHECK(x == 50 && y == 45);
    SDL_SetWindowPosition(the_window(), 50, 10);
    press(SDL_SCANCODE_F12, SDL_KMOD_NONE); /* the title bar was cut off */
    CHECK(has_size(2) && is_on_display());
    SDL_SetWindowPosition(the_window(), 380, 280);
    press(SDL_SCANCODE_F12, SDL_KMOD_NONE); /* grows past the lower right */
    CHECK(has_size(3) && is_on_display());
    host_shutdown();
}

/* The game stands still and shows nothing new. */
static void test_draws_again(void)
{
    CHECK(take("--scale", "2"));
    open_window();
    poll_all(); /* before the first picture */
    host_present(picture, (const uint8_t(*)[3])rgb);

    press(SDL_SCANCODE_F12, SDL_KMOD_NONE);
    CHECK(shows_picture());

    SDL_SetRenderDrawColor(SDL_GetRenderer(the_window()), 0, 0, 0, 255);
    SDL_RenderClear(SDL_GetRenderer(the_window()));
    CHECK(!shows_picture());
    SDL_Event event;
    SDL_zero(event);
    event.type = SDL_EVENT_WINDOW_EXPOSED;
    event.window.windowID = SDL_GetWindowID(the_window());
    SDL_PushEvent(&event);
    CHECK(poll_all() == 0);
    CHECK(shows_picture());
    host_shutdown();
}

static void test_full_screen(void)
{
    CHECK(take("--scale", "2"));
    open_window();
    host_present(picture, (const uint8_t(*)[3])rgb);
    CHECK(!is_full_screen());
    press(SDL_SCANCODE_F11, SDL_KMOD_NONE);
    CHECK(is_full_screen());
    CHECK(!SDL_CursorVisible());
    CHECK(shows_picture());
    press(SDL_SCANCODE_F12, SDL_KMOD_NONE); /* does nothing there */
    CHECK(is_full_screen());
    press(SDL_SCANCODE_F11, SDL_KMOD_NONE);
    CHECK(!is_full_screen());
    CHECK(SDL_CursorVisible());
    CHECK(has_size(2));

    push_key(SDL_SCANCODE_LALT, true, SDL_KMOD_LALT);
    push_key(SDL_SCANCODE_RETURN, true, SDL_KMOD_LALT);
    push_key(SDL_SCANCODE_RETURN, false, SDL_KMOD_LALT);
    push_key(SDL_SCANCODE_LALT, false, SDL_KMOD_NONE);
    CHECK(poll_all() == 0);
    CHECK(is_full_screen());
    host_shutdown();

    CHECK(take("--fullscreen", NULL));
    open_window();
    CHECK(is_full_screen());
    CHECK(!SDL_CursorVisible());
    press(SDL_SCANCODE_F11, SDL_KMOD_NONE);
    CHECK(!is_full_screen());
    CHECK(has_size(2));
    host_shutdown();

    CHECK(take("--scale", "3"));
    open_window();
    press(SDL_SCANCODE_F11, SDL_KMOD_NONE);
    CHECK(!is_full_screen());
    CHECK(has_size(3) && is_on_display());
    host_shutdown();
}

/* Two events of one key press come one after the other. */
static void test_events(void)
{
    host_event_t event;

    open_window();
    poll_all();
    push_key(SDL_SCANCODE_LALT, true, SDL_KMOD_LALT);
    push_key(SDL_SCANCODE_A, true, SDL_KMOD_LALT);
    CHECK(host_poll_event(&event) && event.type == HOST_EVENT_KEY_DOWN && event.scan_code == 56);
    CHECK(host_poll_event(&event) && event.type == HOST_EVENT_KEY_DOWN && event.scan_code == SCAN_A);
    CHECK(!host_poll_event(&event));
    host_shutdown();
}

int main(void)
{
    memset(rgb, 255, sizeof rgb);
    test_options();
    test_sizes();
    test_places();
    test_draws_again();
    test_events();
    test_full_screen();
    return check_result();
}
