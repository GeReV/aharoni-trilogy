#include "isle/game/modes.h"

#include "common/pacer.h"
#include "isle/game/motion.h"

bool modes_is_improved(const game_t *g)
{
    return !g->modes.original;
}

bool modes_is_smooth(const game_t *g)
{
    return modes_is_improved(g) && g->modes.smooth;
}

bool modes_has_repairs(const game_t *g)
{
    return modes_is_improved(g) && g->modes.fixes;
}

/* Returns the sign. */
static const char *switch_mode(modes_t *modes)
{
    modes->original = !modes->original;
    return modes->original ? "ORIGINAL" : "IMPROVED";
}

static const char *switch_part(modes_t *modes, uint8_t key)
{
    switch (key) {
    case SC_F5:
        modes->fixes = !modes->fixes;
        return modes->fixes ? "FIXES ON" : "FIXES OFF";
    case SC_F6:
        modes->fps = modes->fps == FASTER_FPS ? DEFAULT_FPS : FASTER_FPS;
        return modes->fps == FASTER_FPS ? "60 FPS" : "30 FPS";
    default:
        modes->smooth = !modes->smooth;
        return modes->smooth ? "SMOOTH ON" : "SMOOTH OFF";
    }
}

bool modes_take_key(game_t *g, const host_event_t *event)
{
    const char *sign;

    if (event->scan_code < SC_F5 || event->scan_code > SC_F9) {
        return false;
    }

    if (event->type != HOST_EVENT_KEY_DOWN) {
        return true;
    }

    if (event->scan_code == SC_F9) {
        sign = switch_mode(&g->modes);
    } else if (event->scan_code == SC_F7) {
        sign = sound_switch_device(g);
    } else if (g->modes.original) {
        sign = "ORIGINAL";
    } else {
        sign = switch_part(&g->modes, event->scan_code);
    }

    if (g->modes.fps != g->motion.pacer.fps) {
        motion_set_frame_rate(g, g->modes.fps);
    }

    notice_set(&g->notice, sign, host_time_ms());
    return true;
}
