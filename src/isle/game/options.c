#include "isle/game/options.h"

#include "isle/game/bar.h"
#include "isle/game/choice.h"
#include "isle/game/repairs.h"
#include "isle/game/slots.h"
#include "isle/game/window.h"

/* The buttons, by their keys. */
typedef enum option {
    OPTION_LOAD = 2,
    OPTION_SAVE,
    OPTION_EFFECTS,
    OPTION_MUSIC,
    OPTION_SCROLLS,
    OPTION_SPEED,
    OPTION_QUIT,
    OPTION_RETURN
} option_t;

enum {
    MESSAGE_RETURN = 5,
    MESSAGE_LOAD = 7,
    MESSAGE_SAVE = 8,
    MESSAGE_QUIT = 10,
    MESSAGE_YES = 19,
    MESSAGE_NO = 20,
    MESSAGE_SURE = 21,
    MESSAGE_EFFECTS = 47,
    MESSAGE_MUSIC = 48,
    MESSAGE_FAST_SCROLLS = 49, /* the next one: slow */
    MESSAGE_TURBO = 52 /* the one before: for turning it off */
};

void options_change_speed(game_t *g)
{
    g->game_speed = g->game_speed == 0 ? 1 : 0;
}

void options_change_scrolls(game_t *g)
{
    g->fast_scrolls = g->fast_scrolls == 0 ? 1 : 0;
}

/* AskYesNo, ISLE 1000:554f */
static bool ask(game_t *g, int message)
{
    language_t language = (language_t)g->language;

    window_open(g, 60, 72, 251, 127);
    choice_clear(g);
    window_text_aligned(g, 160, 84, text_message(language, message), ALIGN_MIDDLE);
    window_text_button(g, 112, 100, BUTTON_ON, SC_Y, text_message(language, MESSAGE_YES));
    window_text_button(g, 172, 100, BUTTON_ON, SC_N, text_message(language, MESSAGE_NO));
    return window_run(g) == SC_Y;
}

/* The buttons for scrolls and speed say what they would change to. */
static option_t choose(game_t *g)
{
    const int messages[] = {MESSAGE_LOAD, MESSAGE_SAVE,  MESSAGE_EFFECTS, MESSAGE_MUSIC, 0, 0,
                            MESSAGE_QUIT, MESSAGE_RETURN};

    g->line_width = 100;
    window_open(g, 84, 24, 235, 169);
    choice_clear(g);

    for (int option = OPTION_LOAD; option <= OPTION_RETURN; option++) {
        int message = messages[option - OPTION_LOAD];

        if (option == OPTION_SCROLLS) {
            message = MESSAGE_FAST_SCROLLS + g->fast_scrolls;
        } else if (option == OPTION_SPEED) {
            message = MESSAGE_TURBO - g->game_speed;
        }

        window_wide_button(g, 96, 30 + (option - OPTION_LOAD) * 18, 128, BUTTON_ON, (uint8_t)option,
                           text_message((language_t)g->language, message));
    }

    return (option_t)window_run(g);
}

static void load(game_t *g)
{
    /* The original leaves the skin colours of the game before (defect 16). */
    if (slots_load(g, false) && repair_is_on(g, REPAIR_SKIN_COLORS)) {
        for (int side = 0; side < SIDES; side++) {
            colors_set_side(&g->colors, side, g->players[side].race);
        }
    }

    bar_show_year(g);
}

void options_run(game_t *g)
{
    switch (choose(g)) {
    case OPTION_LOAD:
        load(g);
        break;
    case OPTION_SAVE:
        slots_save(g);
        break;
    case OPTION_EFFECTS:
        g->sound.effects_on = !g->sound.effects_on;
        break;
    case OPTION_MUSIC:
        sound_toggle_music(g);
        break;
    case OPTION_SCROLLS:
        options_change_scrolls(g);
        break;
    case OPTION_SPEED:
        options_change_speed(g);
        break;
    case OPTION_QUIT:
        if (ask(g, MESSAGE_SURE)) {
            g->island_result = RESULT_QUIT;
        }

        break;
    default:
        break;
    }
}
