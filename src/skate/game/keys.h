/* keys.h: which keys are down, and the keys pressed but not yet read: what the original's INT 9 handler keeps. */
#ifndef SKATE_GAME_KEYS_H
#define SKATE_GAME_KEYS_H

#include <stdbool.h>
#include <stdint.h>

enum {
    LAST_SCAN_CODE = 100,
    KEY_RING_SIZE = 16
};

/* Scan codes (set 1); the arrows are the number pad's. */
typedef enum scan_code {
    SC_ESC = 1,
    SC_1 = 2,
    SC_2 = 3,
    SC_BACKSPACE = 14,
    SC_ENTER = 28,
    SC_CTRL = 29,
    SC_S = 31,
    SC_Z = 44,
    SC_X = 45,
    SC_LSHIFT = 42,
    SC_COMMA = 51,
    SC_PERIOD = 52,
    SC_RSHIFT = 54,
    SC_ALT = 56,
    SC_SPACE = 57,
    SC_CAPS = 58,
    SC_F1 = 59,
    SC_F2 = 60,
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
    SC_PAD5 = 76,
    SC_RIGHT = 77,
    SC_END = 79,
    SC_DOWN = 80,
    SC_PGDN = 81,
    SC_INS = 82
} scan_code_t;

typedef struct keys {
    bool down[LAST_SCAN_CODE + 1]; /* by scan code, from 1 */
    uint8_t ring[KEY_RING_SIZE + 1]; /* from 1, as in the original; holds one key less than its size */
    uint8_t read, write;
    bool unseen[LAST_SCAN_CODE + 1];        /* went down since the last update */
    bool release_later[LAST_SCAN_CODE + 1]; /* is up again, but the next update shall see it first */
} keys_t;

/* kbd_Install */
void keys_init(keys_t *keys);

/* kbd_Int9Handler. Codes 0 and above 100 change nothing: the original wrote past its table for them. The shift, Ctrl,
 * Alt and lock keys are held but not queued. */
void keys_press(keys_t *keys, uint8_t scan_code);
void keys_release(keys_t *keys, uint8_t scan_code);

/* For a key that may have been tapped between two updates: stays down until keys_update_done if no update saw it. */
void keys_release_after_update(keys_t *keys, uint8_t scan_code);

/* An update has seen the keys. */
void keys_update_done(keys_t *keys);

/* kbd_KeyPressed, SKATE 1f8b:00aa */
bool keys_pending(const keys_t *keys);

/* kbd_Flush, SKATE 1f8b:00ca */
void keys_flush(keys_t *keys);

/* The oldest queued key; 0 when there is none. kbd_ReadScan, SKATE 1f8b:00d5, without its waiting */
uint8_t keys_take(keys_t *keys);

#endif
