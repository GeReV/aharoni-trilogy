/* The switches of the sound unit, and which calls are made. */
#include "isle/game/game.h"
#include "isle/game/sound.h"
#include "tests/common/check.h"

static game_t g;
static int calls, last_call, last_a, last_b;

static void on_call(game_t *game, sound_call_t call, int a, int b, int c, void *context)
{
    (void)game;
    (void)c;
    (void)context;
    calls++;
    last_call = (int)call;
    last_a = a;
    last_b = b;
}

static void start(sound_device_t device)
{
    memset(&g, 0, sizeof g);
    g.hooks.call = on_call;
    sound_init(&g.sound, device);
    calls = 0;
}

static void adlib(void)
{
    start(DEVICE_ADLIB);
    CHECK(g.sound.music_on && g.sound.effects_on && g.sound.track == -1 && g.sound.tick_enabled == 0);
    sound_play_track(&g, 3, false, true);
    CHECK(g.sound.track == 3 && g.sound.tick_enabled == 1 && calls == 1);
    sound_toggle_music(&g);
    CHECK(!g.sound.music_on && g.sound.tick_enabled == 0 && calls == 2);
    sound_play_track(&g, 4, false, true);
    CHECK(g.sound.track == 4 && g.sound.tick_enabled == 0);
    sound_toggle_music(&g); /* asks for the track again */
    CHECK(g.sound.music_on && g.sound.tick_enabled == 1 && calls == 5 && last_call == CALL_PLAY_TRACK && last_a == 4);
    sound_play_tune(&g, 1);
    sound_stop_tune(&g);
    CHECK(g.sound.tick_enabled == 1 && calls == 7);
}

static void speaker(void)
{
    start(DEVICE_SPEAKER);
    CHECK(!g.sound.music_on && !g.sound.effects_on && g.sound.tick_enabled == 0);
    sound_play_track(&g, 2, true, true);
    CHECK(g.sound.track == 2 && g.sound.tick_enabled == 0);
    sound_play_tune(&g, 1); /* the original never set music_on for the speaker */
    CHECK(g.sound.tick_enabled == 0);
    sound_toggle_music(&g);
    sound_play_tune(&g, 1);
    CHECK(g.sound.music_on && g.sound.tick_enabled == 1);
    sound_stop_tune(&g);
    CHECK(g.sound.tick_enabled == 0);
    sound_play_effect(&g, EFFECT_BLOW, 80);
    CHECK(g.sound.tick_enabled == 0);
    sound_play_effect(&g, EFFECT_BLOW, 300);
    CHECK(g.sound.tick_enabled == 1 && last_call == CALL_PLAY_EFFECT && last_a == EFFECT_BLOW && last_b == 300 - 256);
}

static void the_nearest_request_wins(void)
{
    start(DEVICE_ADLIB);
    g.pointer_x = 200;
    g.pointer_y = 200;
    sound_clear_request(&g);
    sound_play_request(&g);
    CHECK(calls == 0);
    sound_request_at(&g, EFFECT_BLOW, 200, 240); /* down counts twice: 80 / 16 */
    CHECK(g.pending.priority == 95 && g.pending.sound == EFFECT_BLOW);
    sound_request_at(&g, EFFECT_SHOT, 120, 200);
    CHECK(g.pending.sound == EFFECT_BLOW);
    sound_request_at(&g, EFFECT_SHOT, 216, 200);
    CHECK(g.pending.priority == 99 && g.pending.sound == EFFECT_SHOT);
    sound_play_request(&g);
    CHECK(calls == 1 && last_a == EFFECT_SHOT && last_b == 99);
    sound_request(&g, EFFECT_WARNING, 63);
    sound_play_request(&g);
    CHECK(calls == 1 && g.pending.priority == 63);
    sound_clear_request(&g);
    sound_request_at(&g, EFFECT_SHOT, 5000, 200);
    CHECK(g.pending.priority == 32);
    g.sound.effects_on = false;
    sound_request(&g, EFFECT_WARNING, 100);
    sound_play_request(&g);
    CHECK(calls == 1);
}

int main(void)
{
    adlib();
    speaker();
    the_nearest_request_wins();
    return check_result();
}
