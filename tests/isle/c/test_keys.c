/* The keyboard's ring and flags, as the original's interrupt handler keeps them. */
#include "isle/game/keys.h"
#include "tests/common/check.h"

static keys_t keys;

static void the_ring_keeps_the_last_15(void)
{
    keys_init(&keys);
    CHECK(!keys_waiting(&keys) && keys_read(&keys) == SC_NONE);

    for (int i = 1; i <= 17; i++) {
        keys_press(&keys, (uint8_t)i);
    }

    for (int i = 3; i <= 17; i++) {
        CHECK(keys_read(&keys) == i);
    }

    CHECK(!keys_waiting(&keys));
    keys_press(&keys, SC_A);
    keys_flush(&keys);
    CHECK(!keys_waiting(&keys) && keys.down[SC_A]);
}

static void shift_and_lock_keys_are_not_queued(void)
{
    static const uint8_t codes[] = {29, 42, 54, 56, 58, 69, 70};

    keys_init(&keys);

    for (size_t i = 0; i < sizeof codes; i++) {
        keys_press(&keys, codes[i]);
        CHECK(keys.down[codes[i]]);
    }

    CHECK(!keys_waiting(&keys));
}

static void codes_that_no_key_has_change_nothing(void)
{
    keys_t before;

    keys_init(&keys);
    before = keys;
    keys_press(&keys, 0);

    for (int code = 101; code <= 255; code++) {
        keys_press(&keys, (uint8_t)code);
        keys_release(&keys, (uint8_t)code);
    }

    CHECK(memcmp(&keys, &before, sizeof keys) == 0);
    keys_press(&keys, 100);
    CHECK(keys.down[100] && keys_read(&keys) == 100);
}

static void a_key_counts_once_until_it_repeats(void)
{
    keys_init(&keys);
    keys_press(&keys, SC_G);
    CHECK(keys_take(&keys, SC_G) && !keys_take(&keys, SC_G));
    keys_press(&keys, SC_G);
    CHECK(keys_take(&keys, SC_G));
    keys_press(&keys, SC_G);
    CHECK(keys_read(&keys) == SC_G && !keys.down[SC_G]);
    keys_press(&keys, SC_G);
    keys_release(&keys, SC_G);
    CHECK(!keys_take(&keys, SC_G) && keys_waiting(&keys));
}

/* For the improved game: a short press must not be over before a turn has looked. */
static void a_short_press_lasts_until_the_turn(void)
{
    keys_init(&keys);
    keys_press(&keys, SC_B);
    keys_release_after_turn(&keys, SC_B);
    CHECK(keys.down[SC_B]);
    keys_turn_done(&keys);
    CHECK(!keys.down[SC_B]);

    keys_press(&keys, SC_B); /* seen by a turn: released at once */
    keys_turn_done(&keys);
    CHECK(keys.down[SC_B]);
    keys_repeat(&keys, SC_B);
    keys_release_after_turn(&keys, SC_B);
    CHECK(!keys.down[SC_B]);

    keys_press(&keys, SC_B); /* pressed again before the turn: it is held */
    keys_release_after_turn(&keys, SC_B);
    keys_press(&keys, SC_B);
    keys_turn_done(&keys);
    CHECK(keys.down[SC_B]);

    keys_press(&keys, SC_RSHIFT); /* it halts the game, which a short press never did */
    keys_release_after_turn(&keys, SC_RSHIFT);
    CHECK(!keys.down[SC_RSHIFT]);
}

int main(void)
{
    a_short_press_lasts_until_the_turn();
    the_ring_keeps_the_last_15();
    shift_and_lock_keys_are_not_queued();
    codes_that_no_key_has_change_nothing();
    a_key_counts_once_until_it_repeats();
    return check_result();
}
