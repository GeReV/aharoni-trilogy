#include "skate/game/keys.h"

#include <string.h>

/* kbd_NoBufferSet */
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

/* kbd_Install, SKATE 1f8b:0109 */
void keys_init(keys_t *keys)
{
    memset(keys, 0, sizeof *keys);
    keys->read = 1;
    keys->write = 1;
}

/* kbd_Int9Handler, SKATE 1f8b:0000 */
void keys_press(keys_t *keys, uint8_t scan_code)
{
    if (scan_code == 0 || scan_code > LAST_SCAN_CODE) {
        return;
    }
    if (!keys->down[scan_code]) {
        keys->unseen[scan_code] = true;
    }
    keys->release_later[scan_code] = false;
    keys->down[scan_code] = true;
    if (!is_queued(scan_code)) {
        return;
    }
    keys->ring[keys->write] = scan_code;
    keys->write++;
    if (keys->write > KEY_RING_SIZE) {
        keys->write = 1;
    }
    if (keys->write == keys->read) {
        keys->read++;
        if (keys->read > KEY_RING_SIZE) {
            keys->read = 1;
        }
    }
}

void keys_release(keys_t *keys, uint8_t scan_code)
{
    if (scan_code == 0 || scan_code > LAST_SCAN_CODE) {
        return;
    }
    keys->down[scan_code] = false;
    keys->unseen[scan_code] = false;
    keys->release_later[scan_code] = false;
}

void keys_release_after_update(keys_t *keys, uint8_t scan_code)
{
    if (scan_code <= LAST_SCAN_CODE && keys->down[scan_code] && keys->unseen[scan_code]) {
        keys->release_later[scan_code] = true;
    } else {
        keys_release(keys, scan_code);
    }
}

void keys_update_done(keys_t *keys)
{
    for (int i = 1; i <= LAST_SCAN_CODE; i++) {
        if (keys->release_later[i]) {
            keys->down[i] = false;
        }
    }

    memset(keys->unseen, 0, sizeof keys->unseen);
    memset(keys->release_later, 0, sizeof keys->release_later);
}

/* kbd_KeyPressed, SKATE 1f8b:00aa */
bool keys_pending(const keys_t *keys)
{
    return keys->write != keys->read;
}

/* kbd_Flush, SKATE 1f8b:00ca */
void keys_flush(keys_t *keys)
{
    keys->write = keys->read;
}

/* kbd_ReadScan, SKATE 1f8b:00d5 */
uint8_t keys_take(keys_t *keys)
{
    if (!keys_pending(keys)) {
        return 0;
    }
    uint8_t scan_code = keys->ring[keys->read];
    keys->read++;
    if (keys->read > KEY_RING_SIZE) {
        keys->read = 1;
    }
    return scan_code;
}
