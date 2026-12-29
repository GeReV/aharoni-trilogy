#include "host/sdl/scaling.h"

enum {
    FIRST_FACTOR = 3, /* of a window, on a display that is not scaled up */
    SMALLEST_STEP = 2, /* where scaling_next starts again */
    MAX_FACTOR = 20
};

static int smaller(int a, int b)
{
    return a < b ? a : b;
}

static int at_least(int least, int value)
{
    return value < least ? least : value;
}

picture_fit_t scaling_fit(int output_w, int output_h, int picture_h)
{
    picture_fit_t fit;

    fit.factor = smaller(output_w / SHOWN_W, output_h / SHOWN_H);

    if (fit.factor > 0) {
        fit.w = SHOWN_W * fit.factor;
        fit.h = SHOWN_H * fit.factor;
        fit.row_factor = (fit.h + picture_h - 1) / picture_h;
    } else {
        fit.w = at_least(1, smaller(output_w, output_h * SHOWN_W / SHOWN_H));
        fit.h = at_least(1, smaller(output_h, output_w * SHOWN_H / SHOWN_W));
        fit.row_factor = 1;
    }

    fit.x = (output_w - fit.w) / 2;
    fit.y = (output_h - fit.h) / 2;
    return fit;
}

static int within(int value, int size)
{
    return value < 0 ? 0 : smaller(value, size - 1);
}

bool scaling_to_picture(const picture_fit_t *fit, int picture_h, int x, int y, int *picture_x, int *picture_y)
{
    int inside_x = within(x - fit->x, fit->w);
    int inside_y = within(y - fit->y, fit->h);

    *picture_x = inside_x * SHOWN_W / fit->w;
    *picture_y = inside_y * picture_h / fit->h;
    return inside_x == x - fit->x && inside_y == y - fit->y;
}

int scaling_largest(int room_w, int room_h)
{
    return at_least(1, smaller(room_w / SHOWN_W, room_h / SHOWN_H));
}

int scaling_start(int asked, float display_scale, int largest)
{
    int factor = asked;

    if (factor == 0) {
        factor = at_least(FIRST_FACTOR, (int)((float)FIRST_FACTOR * display_scale + 0.5f));
    }

    return smaller(factor, largest);
}

int scaling_next(int factor, int largest)
{
    if (factor >= largest) {
        return smaller(SMALLEST_STEP, largest);
    }

    return at_least(SMALLEST_STEP, factor + 1);
}

bool scaling_parse(const char *text, int *factor)
{
    int number = 0;

    if (*text == '\0') {
        return false;
    }

    for (; *text != '\0'; text++) {
        if (*text < '0' || *text > '9') {
            return false;
        }

        number = number * 10 + (*text - '0');

        if (number > MAX_FACTOR) {
            return false;
        }
    }

    if (number == 0) {
        return false;
    }

    *factor = number;
    return true;
}
