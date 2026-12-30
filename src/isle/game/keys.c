#include "isle/game/keys.h"

#include <string.h>

/* kbd_EnglishKeys, ISLE 2690:293e */
const uint8_t english_keys[LAST_SCAN_CODE] = {
    27,  49,  50,  51,  52,  53, 54,  55, 56,  57,  48,  45,  61,  8,   9,   113, 119, 101, 114, 116,
    121, 117, 105, 111, 112, 91, 93,  13, 0,   97,  115, 100, 102, 103, 104, 106, 107, 108, 59,  39,
    96,  0,   92,  122, 120, 99, 118, 98, 110, 109, 44,  46,  47,  0,   0,   0,   32,  0,   0,   0,
    0,   0,   0,   0,   0,   0,  0,   0,  0,   0,   55,  56,  57,  45,  52,  53,  54,  43,  49,  50,
    51,  48,  0,   0,   0,   0,  0,   0,  0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0};

/* kbd_HebrewKeys, ISLE 2690:29a2 */
const uint8_t hebrew_keys[LAST_SCAN_CODE] = {
    27,  49,  50,  51,  52,  53,  54,  55,  56,  57,  48,  45,  61,  8,   9,   47,  39,  151, 152, 128,
    136, 133, 143, 141, 148, 91,  93,  13,  0,   153, 131, 130, 139, 146, 137, 135, 140, 138, 147, 44,
    96,  0,   92,  134, 145, 129, 132, 144, 142, 150, 154, 149, 46,  0,   0,   0,   32,  0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   55,  56,  57,  45,  52,  53,  54,  43,  49,  50,
    51,  48,  0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0};

/* kbd_NotQueued, ISLE 2690:28a8 */
static bool is_queued(uint8_t scan_code)
{
    switch (scan_code) {
    case SC_CTRL:
    case SC_LSHIFT:
    case SC_RSHIFT:
    case SC_ALT:
    case SC_CAPS:
    case SC_NUM:
    case SC_SCROLL:
        return false;
    default:
        return true;
    }
}

static uint8_t next_place(uint8_t place)
{
    return (uint8_t)(place == KEY_RING_SIZE ? 1 : place + 1);
}

void keys_init(keys_t *keys)
{
    memset(keys, 0, sizeof *keys);
    keys->read = 1;
    keys->write = 1;
}

void keys_repeat(keys_t *keys, uint8_t scan_code)
{
    if (scan_code == 0 || scan_code > LAST_SCAN_CODE) {
        return;
    }

    keys->down[scan_code] = true;

    if (!is_queued(scan_code)) {
        return;
    }

    keys->ring[keys->write] = scan_code;
    keys->write = next_place(keys->write);

    if (keys->write == keys->read) {
        keys->read = next_place(keys->read);
    }
}

void keys_press(keys_t *keys, uint8_t scan_code)
{
    keys_repeat(keys, scan_code);

    if (scan_code != 0 && scan_code <= LAST_SCAN_CODE) {
        keys->fresh[scan_code] = true;
        keys->late[scan_code] = false;
    }
}

void keys_release(keys_t *keys, uint8_t scan_code)
{
    if (scan_code <= LAST_SCAN_CODE) {
        keys->down[scan_code] = false;
        keys->late[scan_code] = false;
    }
}

void keys_release_after_turn(keys_t *keys, uint8_t scan_code)
{
    if (scan_code <= LAST_SCAN_CODE && keys->fresh[scan_code] && scan_code != SC_RSHIFT) {
        keys->late[scan_code] = true;
    } else {
        keys_release(keys, scan_code);
    }
}

void keys_turn_done(keys_t *keys)
{
    for (int i = 1; i <= LAST_SCAN_CODE; i++) {
        keys->fresh[i] = false;

        if (keys->late[i]) {
            keys_release(keys, (uint8_t)i);
        }
    }
}

bool keys_waiting(const keys_t *keys)
{
    return keys->write != keys->read;
}

void keys_flush(keys_t *keys)
{
    keys->write = keys->read;
}

uint8_t keys_read(keys_t *keys)
{
    if (!keys_waiting(keys)) {
        return SC_NONE;
    }

    uint8_t scan_code = keys->ring[keys->read];

    keys->down[scan_code] = false;
    keys->read = next_place(keys->read);
    return scan_code;
}

bool keys_take(keys_t *keys, scan_code_t scan_code)
{
    bool was_down = keys->down[scan_code];

    keys->down[scan_code] = false;
    return was_down;
}
