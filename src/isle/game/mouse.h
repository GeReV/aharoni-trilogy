/* mouse.h: the mouse as the original's driver (INT 33h) reports it: a place in units of 640 by 200, the buttons, and how
 * often each was pressed since the last question. */
#ifndef ISLE_GAME_MOUSE_H
#define ISLE_GAME_MOUSE_H

#include <stdbool.h>
#include <stdint.h>

typedef enum mouse_button {
    MOUSE_LEFT,
    MOUSE_RIGHT,
    MOUSE_BUTTONS
} mouse_button_t;

typedef struct mouse {
    bool missing;
    bool key_control; /* the keyboard is used instead */
    int16_t x, y; /* in the driver's units */
    int16_t rest_y; /* a count that is not a whole unit yet */
    bool down[MOUSE_BUTTONS];
    int16_t presses[MOUSE_BUTTONS]; /* since the last question */
    int16_t press_x[MOUSE_BUTTONS], press_y[MOUSE_BUTTONS]; /* where the last one was, in the driver's units */
} mouse_t;

/* Without a mouse the game is played with the keyboard. mou_Detect, ISLE 242a:0069 */
void mouse_init(mouse_t *m, bool present, bool key_control);

/* ---- what the player does ---- */

/* As the hand moves it, in counts of the mouse: eight for 8 units across, sixteen for 8 units down. */
void mouse_move(mouse_t *m, int counts_x, int counts_y);

/* In the driver's units, up to its edges. */
void mouse_shift(mouse_t *m, int dx, int dy);
void mouse_put(mouse_t *m, int x, int y);

/* To a place of the picture. */
void mouse_put_in_picture(mouse_t *m, int x, int y);

void mouse_press(mouse_t *m, mouse_button_t button);
void mouse_release(mouse_t *m, mouse_button_t button);

/* ---- what the game asks ---- */

/* To the middle, for mouse_take_motion. mou_Centre, ISLE 242a:015a */
void mouse_center(mouse_t *m);

/* How far it is from the middle; then puts it there. mou_ReadMotion, ISLE 242a:0197 */
void mouse_take_motion(mouse_t *m, int16_t *dx, int16_t *dy);

/* The place in the picture, a few pixels inside its edges. mou_GetPos, ISLE 242a:0210 */
void mouse_place(const mouse_t *m, int *x, int *y);

/* False with keyboard control. mou_ButtonDown, ISLE 242a:02c1 */
bool mouse_is_down(const mouse_t *m, mouse_button_t button);

/* Whether it was pressed since the last question. mou_ButtonPressed, ISLE 242a:0312 */
bool mouse_pressed(mouse_t *m, mouse_button_t button);

#endif
