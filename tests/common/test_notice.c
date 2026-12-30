/* The sign that names a mode: how long it is there, and where it is drawn. */
#include "common/notice.h"

#include <stdlib.h>
#include <string.h>

#include "tests/common/check.h"

enum {
    ROW = 320,
    ROWS = 60,
    BACK = 7,
    LETTER = 15,
    EDGE = 0
};

static uint8_t pixels[ROW * ROWS];

typedef struct extent {
    int left, right, top, bottom, count;
} extent_t;

static extent_t paint(const char *text, int center_x)
{
    notice_t n = {"", 0};
    extent_t e = {ROW, -1, ROWS, -1, 0};

    memset(pixels, BACK, sizeof pixels);
    notice_set(&n, text, 0);
    notice_paint(&n, pixels, center_x, LETTER, EDGE);

    for (int i = 0; i < ROW * ROWS; i++) {
        if (pixels[i] == BACK) {
            continue;
        }

        int x = i % ROW, y = i / ROW;
        e.left = x < e.left ? x : e.left;
        e.right = x > e.right ? x : e.right;
        e.top = y < e.top ? y : e.top;
        e.bottom = y > e.bottom ? y : e.bottom;
        e.count++;
    }

    return e;
}

static void test_time(void)
{
    notice_t n = {"", 0};

    CHECK(!notice_is_shown(&n, 0));
    notice_set(&n, "ORIGINAL", 100);
    CHECK(notice_is_shown(&n, 100) && notice_is_shown(&n, 100 + NOTICE_MS - 1));
    CHECK(!notice_is_shown(&n, 100 + NOTICE_MS));
    notice_set(&n, "ORIGINAL", UINT32_MAX - 10); /* the clock wraps */
    CHECK(notice_is_shown(&n, NOTICE_MS - 12) && !notice_is_shown(&n, NOTICE_MS - 11));
}

static void test_place(void)
{
    extent_t e = paint("ORIGINAL", 160);

    CHECK(e.top == 23 && e.bottom == 38 && e.count > 300);
    CHECK(abs((160 - e.left) - (e.right + 1 - 160)) <= 1);
    e = paint("SMOOTH OFF", 160);
    CHECK(e.top == 23 && e.bottom == 38 && abs((160 - e.left) - (e.right + 1 - 160)) <= 1);
}

static void test_every_sign_can_be_written(void)
{
    static const char *const signs[] = {
        "ORIGINAL",   "IMPROVED", "60 FPS",  "30 FPS",           "SMOOTH ON",
        "SMOOTH OFF", "ADLIB",    "SPEAKER", "SCORES NOT SAVED", "SCORE FILE IS FOREIGN",
        "FIXES ON",   "FIXES OFF"};

    for (size_t i = 0; i < sizeof signs / sizeof signs[0]; i++) {
        for (const char *letter = signs[i]; *letter != '\0'; letter++) {
            char text[2] = "";
            text[0] = *letter;
            CHECK(*letter == ' ' || paint(text, 160).count > 0);
        }
    }
}

/* What does not fit is cut: nothing comes out at the other side. */
static void test_cut_at_the_side(void)
{
    extent_t e = paint("ORIGINAL", 2);

    CHECK(e.count > 0 && e.left == 0 && e.right < 60 && e.top == 23 && e.bottom == 38);
}

static void test_long_text_is_cut(void)
{
    notice_t n = {"", 0};

    notice_set(&n, "ORIGINAL ORIGINAL ORIGINAL ORIGINAL", 0);
    CHECK(strlen(n.text) == NOTICE_TEXT_SIZE - 1);
}

int main(void)
{
    test_time();
    test_place();
    test_every_sign_can_be_written();
    test_cut_at_the_side();
    test_long_text_is_cut();
    return check_result();
}
