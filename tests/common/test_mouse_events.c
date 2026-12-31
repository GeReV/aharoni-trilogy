#include "host/dos/mouse_events.h"

#include <string.h>

#include "tests/common/check.h"

static mouse_events_t mouse;

/* "d" and "u" for the left button's events that wait, "D" and "U" for the right one's. */
static const char *waiting(void)
{
    static char text[MOUSE_RING_SIZE + 1];
    host_event_t event;
    int count = 0;

    while (mouse_events_take(&mouse, &event)) {
        const char *letters = event.button == HOST_BUTTON_LEFT ? "du" : "DU";

        text[count++] = letters[event.type == HOST_EVENT_BUTTON_UP];
    }

    text[count] = '\0';
    return text;
}

static const char *tell(host_button_t button, int presses, int releases, bool down)
{
    mouse_report_t report = {0};

    report.presses = presses;
    report.releases = releases;
    report.down = down;
    mouse_events_report(&mouse, button, &report);
    return waiting();
}

static void begin(bool down)
{
    mouse_events_begin(&mouse, down ? 1U << HOST_BUTTON_LEFT : 0);
}

static void test_counts(void)
{
    static const struct {
        bool told, down;
        int presses, releases;
        const char *events;
    } cases[] = {
        {false, false, 0, 0, ""},     {false, true, 1, 0, "d"},   {false, false, 1, 1, "du"},
        {false, false, 2, 2, "dudu"}, {false, true, 2, 1, "dud"}, {true, true, 0, 0, ""},
        {true, false, 0, 1, "u"},     {true, true, 1, 1, "ud"},   {true, false, 1, 2, "udu"},
    };

    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        begin(cases[i].told);
        CHECK(strcmp(tell(HOST_BUTTON_LEFT, cases[i].presses, cases[i].releases, cases[i].down), cases[i].events) == 0);
        CHECK(strcmp(tell(HOST_BUTTON_LEFT, 0, 0, cases[i].down), "") == 0);
        CHECK(strcmp(tell(HOST_BUTTON_LEFT, 0, 0, cases[i].down), "") == 0);
    }
}

/* The two counts are asked for one after the other, and the button may move between the questions. */
static void test_between_two_questions(void)
{
    begin(false);
    tell(HOST_BUTTON_LEFT, 0, 0, false);
    tell(HOST_BUTTON_LEFT, 0, 0, false);
    CHECK(strcmp(tell(HOST_BUTTON_LEFT, 0, 0, true), "") == 0); /* pressed after the first */
    CHECK(strcmp(tell(HOST_BUTTON_LEFT, 1, 0, true), "d") == 0);
    CHECK(strcmp(tell(HOST_BUTTON_LEFT, 0, 1, false), "u") == 0);

    begin(false);
    CHECK(strcmp(tell(HOST_BUTTON_LEFT, 0, 1, false), "") == 0); /* a whole click after the first */
    CHECK(strcmp(tell(HOST_BUTTON_LEFT, 1, 0, false), "du") == 0);
    CHECK(strcmp(tell(HOST_BUTTON_LEFT, 0, 0, false), "") == 0);
}

/* A driver that miscounts must not leave a button held for ever. */
static void test_wrong_counts(void)
{
    begin(true);
    CHECK(strcmp(tell(HOST_BUTTON_LEFT, 0, 0, false), "") == 0);
    CHECK(strcmp(tell(HOST_BUTTON_LEFT, 0, 0, false), "u") == 0);
    CHECK(strcmp(tell(HOST_BUTTON_LEFT, 0, 0, true), "") == 0);
    CHECK(strcmp(tell(HOST_BUTTON_LEFT, 0, 0, true), "d") == 0);

    begin(false);
    CHECK(strcmp(tell(HOST_BUTTON_LEFT, 0, 3, false), "") == 0);
    CHECK(strcmp(tell(HOST_BUTTON_LEFT, 0, 0, false), "") == 0);
    CHECK(strcmp(tell(HOST_BUTTON_LEFT, 0, 0, false), "") == 0);
    CHECK(strcmp(tell(HOST_BUTTON_LEFT, 1, 0, true), "d") == 0); /* and stays down */
}

static void test_very_many(void)
{
    begin(false);
    const char *events = tell(HOST_BUTTON_LEFT, 200, 200, false);

    CHECK(strlen(events) >= 2 && strlen(events) <= MOUSE_RING_SIZE && events[strlen(events) - 1] == 'u');
    CHECK(strcmp(tell(HOST_BUTTON_LEFT, 0, 0, false), "") == 0);
    events = tell(HOST_BUTTON_LEFT, 200, 199, true);
    CHECK(events[strlen(events) - 1] == 'd');
}

static void test_places_and_buttons(void)
{
    mouse_report_t report = {0};
    host_event_t event;

    begin(false);
    report.presses = report.releases = 1;
    report.x = 10;
    report.y = 20;
    report.release_x = 30;
    report.release_y = 40;
    mouse_events_report(&mouse, HOST_BUTTON_LEFT, &report);
    CHECK(mouse_events_take(&mouse, &event) && event.type == HOST_EVENT_BUTTON_DOWN && event.x == 10 && event.y == 20);
    CHECK(mouse_events_take(&mouse, &event) && event.type == HOST_EVENT_BUTTON_UP && event.x == 30 && event.y == 40);

    CHECK(strcmp(tell(HOST_BUTTON_LEFT, 1, 0, true), "d") == 0);
    CHECK(strcmp(tell(HOST_BUTTON_RIGHT, 1, 1, false), "DU") == 0);
    CHECK(strcmp(tell(HOST_BUTTON_LEFT, 0, 1, false), "u") == 0);
}

/* A button that is held at the beginning was not pressed for us, but it can be let go. */
static void test_begin(void)
{
    mouse_report_t report = {0};

    begin(true);
    report.presses = report.releases = 1;
    report.down = true;
    mouse_events_report(&mouse, HOST_BUTTON_LEFT, &report);
    mouse_events_begin(&mouse, 1U << HOST_BUTTON_RIGHT);
    CHECK(strcmp(waiting(), "") == 0);
    CHECK(strcmp(tell(HOST_BUTTON_LEFT, 1, 0, true), "d") == 0);

    for (int i = 0; i < 3; i++) {
        CHECK(strcmp(tell(HOST_BUTTON_RIGHT, 0, 0, true), "") == 0);
    }

    CHECK(strcmp(tell(HOST_BUTTON_RIGHT, 0, 1, false), "U") == 0);
}

int main(void)
{
    test_counts();
    test_between_two_questions();
    test_wrong_counts();
    test_very_many();
    test_places_and_buttons();
    test_begin();
    return check_result();
}
