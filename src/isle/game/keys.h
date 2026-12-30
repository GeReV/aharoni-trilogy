/* keys.h: which keys are down, and the keys pressed but not yet read: what the original's INT 9 handler keeps. */
#ifndef ISLE_GAME_KEYS_H
#define ISLE_GAME_KEYS_H

#include <stdbool.h>
#include <stdint.h>

enum {
    LAST_SCAN_CODE = 100,
    KEY_RING_SIZE = 16
};

/* Scan codes (set 1); the arrows are the number pad's. */
typedef enum scan_code {
    SC_NONE = 0,
    SC_ESC = 1,
    SC_DIGIT_1 = 2,
    SC_DIGIT_2 = 3,
    SC_DIGIT_6 = 7,
    SC_DIGIT_7 = 8,
    SC_DIGIT_8 = 9,
    SC_BACKSPACE = 14,
    SC_TAB = 15,
    SC_W = 17,
    SC_E = 18,
    SC_R = 19,
    SC_T = 20,
    SC_Y = 21,
    SC_U = 22,
    SC_I = 23,
    SC_O = 24,
    SC_P = 25,
    SC_ENTER = 28,
    SC_CTRL = 29,
    SC_A = 30,
    SC_S = 31,
    SC_D = 32,
    SC_F = 33,
    SC_G = 34,
    SC_H = 35,
    SC_K = 37,
    SC_L = 38,
    SC_LSHIFT = 42,
    SC_B = 48,
    SC_N = 49,
    SC_M = 50,
    SC_RSHIFT = 54,
    SC_ALT = 56,
    SC_SPACE = 57,
    SC_CAPS = 58,
    SC_F2 = 60,
    SC_F5 = 63,
    SC_F6 = 64,
    SC_F7 = 65,
    SC_F8 = 66,
    SC_F9 = 67,
    SC_NUM = 69,
    SC_SCROLL = 70,
    SC_HOME = 71,
    SC_UP = 72,
    SC_PGUP = 73,
    SC_LEFT = 75,
    SC_RIGHT = 77,
    SC_GREY_PLUS = 78,
    SC_END = 79,
    SC_DOWN = 80,
    SC_PGDN = 81,
    SC_DELETE = 83
} scan_code_t;

typedef struct keys {
    bool down[LAST_SCAN_CODE + 1]; /* by scan code, from 1 */
    uint8_t ring[KEY_RING_SIZE + 1]; /* from 1, as in the original; holds one key less than its size */
    uint8_t read, write;
    bool fresh[LAST_SCAN_CODE + 1]; /* pressed since the last turn, for keys_release_after_turn */
    bool late[LAST_SCAN_CODE + 1]; /* released, which counts after the next one */
} keys_t;

/* What each key types, by scan code from 1 on; 0: nothing. */
extern const uint8_t english_keys[LAST_SCAN_CODE], hebrew_keys[LAST_SCAN_CODE];

/* kbd_Install, ISLE 24ad:0130 */
void keys_init(keys_t *keys);

/* Codes 0 and above 100 change nothing: the original wrote past its table for them. The shift, Ctrl, Alt and lock keys
 * are held but not queued. When the ring is full, the oldest key is lost. kbd_Int9Handler, ISLE 24ad:0000 */
void keys_press(keys_t *keys, uint8_t scan_code);
void keys_release(keys_t *keys, uint8_t scan_code);

/* As a PC's keyboard does it while a key is held. */
void keys_repeat(keys_t *keys, uint8_t scan_code);

/* For the improved game, whose turns look which keys are down: a key that no turn has seen yet stays down until one has.
 * Not the right Shift, which halts the game. */
void keys_release_after_turn(keys_t *keys, uint8_t scan_code);
void keys_turn_done(keys_t *keys);

/* kbd_KeyWaiting, ISLE 24ad:00aa */
bool keys_waiting(const keys_t *keys);

/* kbd_Flush, ISLE 24ad:00d2 */
void keys_flush(keys_t *keys);

/* The oldest queued key, which then counts as up until it repeats; SC_NONE when there is none. kbd_ReadKey,
 * ISLE 24ad:00e4, without its waiting */
uint8_t keys_read(keys_t *keys);

/* Whether a key is down; marks it as up, so that it counts once. kbd_TakeKey, ISLE 24ad:0190 */
bool keys_take(keys_t *keys, scan_code_t scan_code);

#endif
