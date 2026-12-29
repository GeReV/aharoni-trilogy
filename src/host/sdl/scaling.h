/* scaling.h: how large the picture is shown, in whole factors, so that every pixel of the game is an equal block of
 * the display's. Arithmetic only: no SDL. */
#ifndef HOST_SDL_SCALING_H
#define HOST_SDL_SCALING_H

#include <stdbool.h>

/* The shape on the screen, at 1x, for pictures of 200 and of 240 lines: the pixels of a 320x200 picture were taller
 * than wide. */
enum {
    SHOWN_W = 320,
    SHOWN_H = 240
};

typedef struct picture_fit {
    int factor;     /* whole; 0: smaller than 1x, made to fit */
    int x, y, w, h; /* in the output's pixels, centred */
    int row_factor; /* how high each row is drawn first; h is that times the lines, or less: then rows are blended */
} picture_fit_t;

/* The largest whole factor in an output of this many pixels. */
picture_fit_t scaling_fit(int output_w, int output_h, int picture_h);

/* Which pixel of the picture is shown at this place of the output; the nearest one if it is beside the picture, and then
 * false. */
bool scaling_to_picture(const picture_fit_t *fit, int picture_h, int x, int y, int *picture_x, int *picture_y);

/* The largest factor a window can have in this room; at least 1. */
int scaling_largest(int room_w, int room_h);

/* The first window's factor. asked is 0 if the player named none; then it follows how much the display is scaled up. */
int scaling_start(int asked, float display_scale, int largest);

/* The size after this one: 2, 3 and so on to the largest, then 2 again. */
int scaling_next(int factor, int largest);

/* A factor from 1 to 20, in digits only. */
bool scaling_parse(const char *text, int *factor);

#endif
