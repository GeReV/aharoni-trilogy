/* The mouse of the headless host, which the games' tests rely on. */
#include "host/headless/host_headless.h"
#include "tests/common/check.h"

const host_program_t host_program = {"test", "Test"};

static bool takes(host_event_type_t type, int detail)
{
    host_event_t event;

    if (!host_poll_event(&event) || event.type != type) {
        return false;
    }

    return (type == HOST_EVENT_KEY_DOWN ? event.scan_code : event.button) == detail;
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

    CHECK(!host_has_mouse());
    headless_set_mouse(true);
    CHECK(host_has_mouse());
    CHECK(headless_mouse_mode() == HOST_MOUSE_OFF);
    headless_push_button(HOST_EVENT_BUTTON_DOWN, HOST_BUTTON_LEFT, 0);
    headless_push_motion(3, 4, 0);
    CHECK(!host_poll_event(&event));
    CHECK(has_moved(0, 0));
}

static void test_order(void)
{
    host_event_t event;

    host_set_mouse_mode(HOST_MOUSE_MOTION);
    headless_push(HOST_EVENT_KEY_DOWN, 30, 0);
    headless_push_button(HOST_EVENT_BUTTON_DOWN, HOST_BUTTON_RIGHT, 0);
    headless_push_motion(3, 4, 0);
    headless_push_motion(-1, 6, 0);
    headless_push(HOST_EVENT_KEY_DOWN, 31, 0);
    headless_push_button(HOST_EVENT_BUTTON_UP, HOST_BUTTON_RIGHT, 5);
    CHECK(takes(HOST_EVENT_KEY_DOWN, 30));
    CHECK(takes(HOST_EVENT_BUTTON_DOWN, HOST_BUTTON_RIGHT));
    CHECK(takes(HOST_EVENT_KEY_DOWN, 31));
    CHECK(!host_poll_event(&event));
    CHECK(has_moved(2, 10));
    CHECK(has_moved(0, 0));
    headless_advance(5);
    CHECK(takes(HOST_EVENT_BUTTON_UP, HOST_BUTTON_RIGHT));
}

static void test_place(void)
{
    host_event_t event;
    int x, y;

    host_set_mouse_mode(HOST_MOUSE_PLACE);
    host_mouse_place(&x, &y);
    CHECK(x == 160 && y == 100);
    headless_push_place(20, 30, 0);
    headless_push_button(HOST_EVENT_BUTTON_DOWN, HOST_BUTTON_LEFT, 0);
    headless_push_place(400, -3, 0);
    CHECK(host_poll_event(&event) && event.x == 20 && event.y == 30);
    CHECK(!host_poll_event(&event));
    host_mouse_place(&x, &y);
    CHECK(x == 319 && y == 0);
}

int main(void)
{
    test_off();
    test_order();
    test_place();
    return check_result();
}
