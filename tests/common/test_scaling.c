/* The arithmetic of whole factors: src/host/sdl/scaling.c. */
#include <stddef.h>

#include "host/sdl/scaling.h"
#include "tests/common/check.h"

static void test_fit(void)
{
    static const struct {
        int output_w, output_h, lines;
        picture_fit_t fit;
    } cases[] = {
        {640, 480, 240, {2, 0, 0, 640, 480, 2}},       {1920, 1080, 240, {4, 320, 60, 1280, 960, 4}},
        {1366, 768, 240, {3, 203, 24, 960, 720, 3}},   {2560, 1440, 240, {6, 320, 0, 1920, 1440, 6}},
        {3840, 2160, 240, {9, 480, 0, 2880, 2160, 9}}, {1080, 1920, 240, {3, 60, 600, 960, 720, 3}},
        {960, 720, 200, {3, 0, 0, 960, 720, 4}},       {1600, 1200, 200, {5, 0, 0, 1600, 1200, 6}},
        {200, 200, 240, {0, 0, 25, 200, 150, 1}},
    };

    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        picture_fit_t fit = scaling_fit(cases[i].output_w, cases[i].output_h, cases[i].lines);
        const picture_fit_t *expected = &cases[i].fit;

        if (fit.factor != expected->factor || fit.x != expected->x || fit.y != expected->y || fit.w != expected->w ||
            fit.h != expected->h || fit.row_factor != expected->row_factor) {
            fprintf(stderr, "%dx%d, %d lines: factor %d at %d, %d, %dx%d, rows %d\n", cases[i].output_w,
                    cases[i].output_h, cases[i].lines, fit.factor, fit.x, fit.y, fit.w, fit.h, fit.row_factor);
            CHECK(!"the expected fit");
        }
    }

    picture_fit_t tiny = scaling_fit(1, 1, 200);
    CHECK(tiny.factor == 0 && tiny.w >= 1 && tiny.h >= 1 && tiny.row_factor == 1);
}

static void test_window_sizes(void)
{
    CHECK(scaling_largest(1920, 1040) == 4);
    CHECK(scaling_largest(300, 200) == 1);

    CHECK(scaling_start(0, 1.0f, 4) == 3);
    CHECK(scaling_start(0, 1.0f, 2) == 2);
    CHECK(scaling_start(0, 1.5f, 8) == 5);
    CHECK(scaling_start(0, 2.0f, 8) == 6);
    CHECK(scaling_start(9, 1.0f, 4) == 4);
    CHECK(scaling_start(2, 2.0f, 8) == 2);

    CHECK(scaling_next(2, 4) == 3);
    CHECK(scaling_next(4, 4) == 2);
    CHECK(scaling_next(1, 4) == 2);
    CHECK(scaling_next(0, 4) == 2);
    CHECK(scaling_next(1, 1) == 1);
    CHECK(scaling_next(6, 4) == 2);
}

static bool shows(const picture_fit_t *fit, int lines, int x, int y, int picture_x, int picture_y)
{
    int found_x, found_y;
    bool inside = scaling_to_picture(fit, lines, x, y, &found_x, &found_y);

    return inside && found_x == picture_x && found_y == picture_y;
}

static void test_to_picture(void)
{
    picture_fit_t fit = scaling_fit(1000, 730, 240); /* 3x, with borders of 20 and 5 */
    int x, y;

    CHECK(shows(&fit, 240, 20, 5, 0, 0));
    CHECK(shows(&fit, 240, 22, 7, 0, 0));
    CHECK(shows(&fit, 240, 23, 8, 1, 1));
    CHECK(shows(&fit, 240, 979, 724, 319, 239));
    CHECK(!scaling_to_picture(&fit, 240, 19, 300, &x, &y) && x == 0 && y == 98);
    CHECK(!scaling_to_picture(&fit, 240, 990, 729, &x, &y) && x == 319 && y == 239);

    fit = scaling_fit(640, 480, 200); /* rows of 2 and 3 pixels */
    CHECK(shows(&fit, 200, 639, 479, 319, 199));
    fit = scaling_fit(160, 120, 240); /* smaller than the picture */
    CHECK(shows(&fit, 240, 159, 119, 318, 238));
}

static void test_parse(void)
{
    static const char *const wrong[] = {"0", "21", "2x", "", "-2", "+2", " 2", "99999999999"};
    int factor = 0;

    CHECK(scaling_parse("1", &factor) && factor == 1);
    CHECK(scaling_parse("2", &factor) && factor == 2);
    CHECK(scaling_parse("20", &factor) && factor == 20);

    for (size_t i = 0; i < sizeof wrong / sizeof wrong[0]; i++) {
        CHECK(!scaling_parse(wrong[i], &factor));
    }
}

int main(void)
{
    test_fit();
    test_window_sizes();
    test_to_picture();
    test_parse();
    return check_result();
}
