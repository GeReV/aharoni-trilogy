#include "isle/game/slots.h"

#include <string.h>

#include "host/host.h"
#include "isle/game/bar.h"
#include "isle/game/choice.h"
#include "isle/game/saves.h"
#include "isle/game/scenes.h"
#include "isle/game/text_input.h"
#include "isle/game/window.h"

enum {
    FIRST_KEY = 2, /* of the slots' buttons */
    NO_SLOT = 0,
    MESSAGE_EXIT = 5,
    MESSAGE_TITLE = 14,
    MESSAGE_EMPTY = 15,
    MESSAGE_CHOOSE = 16,
    MESSAGE_NOT_SAVED = 17,
    MESSAGE_NOT_LOADED = 18
};

typedef struct slot {
    int number; /* from 1, or NO_SLOT */
    bool empty; /* or it has no title */
    uint8_t title[SAVE_TITLE_SIZE];
} slot_t;

static const char *message(const game_t *g, int number)
{
    return text_message((language_t)g->language, number);
}

static void draw_slot(game_t *g, slot_t *slot, int number)
{
    char text[SAVE_TITLE_SIZE];

    slot->number = number;
    slot->empty = saves_describe(g, number, slot->title) != SAVE_READ;

    if (!slot->empty) {
        memcpy(text, slot->title + 1, slot->title[0]);
        text[slot->title[0]] = '\0';
    }

    window_wide_button(g, 80, number * 14 + 50, 160, BUTTON_ON, (uint8_t)(number - 1 + FIRST_KEY),
                       slot->empty ? message(g, MESSAGE_EMPTY) : text);
}

/* ChooseSlot, ISLE 1000:4f50 */
static slot_t choose_slot(game_t *g, bool from_menu)
{
    slot_t slots[SAVE_SLOTS], none = {NO_SLOT, true, {0}};
    uint8_t key;

    if (from_menu) {
        scene_draw_window(g, 68, 36, 251, 155);
    } else {
        window_open(g, 68, 36, 251, 155);
    }

    choice_clear(g);
    window_text_aligned(g, 160, 46, message(g, MESSAGE_CHOOSE), ALIGN_MIDDLE);

    for (int i = 0; i < SAVE_SLOTS; i++) {
        draw_slot(g, &slots[i], i + 1);
    }

    window_text_button(g, 140, 138, BUTTON_ON, SC_ESC, message(g, MESSAGE_EXIT));

    if (from_menu) {
        key = choice_wait(g, (uint8_t)(1 - g->renderer.draw_page));
    } else {
        key = window_run(g);
    }

    if (key < FIRST_KEY || key >= FIRST_KEY + SAVE_SLOTS) {
        return none;
    }

    return slots[key - FIRST_KEY];
}

/* AskString, ISLE 1000:4eb8 */
static void ask_title(game_t *g, uint8_t title[SAVE_TITLE_SIZE])
{
    window_open(g, 60, 72, 251, 127);
    window_text_aligned(g, 160, 84, message(g, MESSAGE_TITLE), ALIGN_MIDDLE);
    window_unroll(g);
    text_input(g, 80, 100, SAVE_TITLE_LENGTH, title);
}

void slots_save(game_t *g)
{
    slot_t slot = choose_slot(g, false);

    if (slot.number == NO_SLOT) {
        return;
    }

    if (slot.empty) {
        slot.title[0] = 0;
    }

    ask_title(g, slot.title);

    if (slot.title[0] != 0 && !saves_write(g, slot.number, slot.title)) {
        bar_add_numbered_message(g, MESSAGE_NOT_SAVED);
    }
}

bool slots_load(game_t *g, bool from_menu)
{
    slot_t slot = choose_slot(g, from_menu);

    if (slot.empty) {
        return false;
    }

    if (saves_read(g, slot.number) == SAVE_READ) {
        return true;
    }

    if (from_menu) {
        notice_set(&g->notice, "GAME NOT LOADED", host_time_ms()); /* the original says nothing there */
    } else {
        bar_add_numbered_message(g, MESSAGE_NOT_LOADED);
    }

    return false;
}
