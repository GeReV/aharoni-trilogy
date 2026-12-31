/* dump_tables: prints the game's tables, a line each, and its texts as hexadecimal bytes, for test_tables.py. */
#include <stdio.h>

#include "isle/game/driver.h"
#include "isle/game/game.h"
#include "isle/game/tables.h"

/* The table can be of any type of small numbers. */
#define PRINT(name)                                                     \
    do {                                                                \
        printf(#name);                                                  \
        for (size_t i = 0; i < sizeof(name) / sizeof((name)[0]); i++) { \
            printf(" %d", (name)[i]);                                   \
        }                                                               \
        printf("\n");                                                   \
    } while (0)

static void print_text(const char *text)
{
    printf(" ");

    for (; *text != '\0'; text++) {
        printf("%02x", (unsigned char)*text);
    }
}

static void print_texts(const char *name, const char *(*text)(language_t language, int number), int first, int last)
{
    printf("%s", name);

    for (int language = ENGLISH; language <= HEBREW; language++) {
        for (int i = first; i <= last; i++) {
            print_text(text((language_t)language, i));
        }
    }

    printf("\n");
}

static void print_by_kind(const char *name, int (*value)(int kind), int first, int last)
{
    printf("%s", name);

    for (int kind = first; kind <= last; kind++) {
        printf(" %d", value(kind));
    }

    printf("\n");
}

static void print_flat_tables(void)
{
    PRINT(crop_cells);
    PRINT(coin_columns);
    PRINT(coin_rows);
    PRINT(menu_sizes);
    PRINT(menu_kinds);
    PRINT(star_colors);
    PRINT(wave_heights);
    PRINT(trail_steps);
}

static void print_more_flat_tables(void)
{
    PRINT(bob_heights);
    PRINT(rise_heights);
    PRINT(english_keys);
    PRINT(hebrew_keys);
    PRINT(order_keys);
}

static void print_tables_of_two_sizes(void)
{
    printf("directions");

    for (int i = 0; i < 9; i++) {
        printf(" %d", directions[i / 3][i % 3]);
    }

    printf("\ndebris");

    for (int i = 0; i < DEBRIS_KINDS * 2; i++) {
        printf(" %d", debris[i / 2][i % 2]);
    }

    printf("\n");
}

static int strength_of(int place)
{
    enum {
        UNITS = KIND_SPY - KIND_PEASANT + 1
    };

    int kind = KIND_PEASANT + place % UNITS;

    return place < UNITS ? least_strength_of(kind) : best_strength_of(kind);
}

static void print_sounds(void)
{
    for (int i = 0; i < TUNES; i++) {
        printf("tune%d", i + 1);

        for (int j = 0; j < driver_tunes[i].count; j++) {
            printf(" %d %d", driver_tunes[i].steps[j].length, driver_tunes[i].steps[j].divisor);
        }

        printf("\n");
    }

    PRINT(driver_effect_instruments);
    printf("driver_sweeps");

    for (int i = 0; i < EFFECTS; i++) {
        const sweep_t *s = &driver_sweeps[i];

        printf(" %d %d %d %d", s->divisor, s->change, s->growth, s->steps);
    }

    printf("\n");
}

int main(void)
{
    print_sounds();
    print_flat_tables();
    print_more_flat_tables();
    print_tables_of_two_sizes();
    print_by_kind("strengths", strength_of, 0, (KIND_SPY - KIND_PEASANT + 1) * 2 - 1);
    print_by_kind("trainers", trainer_of, KIND_MONK, KIND_SPY);
    print_by_kind("unit_pictures", picture_of, KIND_PEASANT, KIND_LONG_BOW);
    print_by_kind("build_times", build_time_of, KIND_HOME, KIND_WIND_MILL);
    print_by_kind("hit_points", hit_points_of, KIND_PEASANT, KIND_FORTRESS);
    print_by_kind("prices", price_of, KIND_MONK, KIND_LONG_BOW);
    print_by_kind("upkeeps", upkeep_of, KIND_HOME, KIND_HEALING);
    print_texts("messages", text_message, 1, MESSAGE_COUNT);
    print_texts("stories", text_story, 1, STORY_COUNT);
    print_texts("kind_names", text_kind, KIND_PEASANT, KIND_LONG_BOW);
    print_texts("island_names", text_island, 1, ISLAND_COUNT);
    print_texts("order_names", text_order, ORDER_NONE, ORDER_WAIT_ATTACK);
    print_texts("people_names", text_people, 1, PEOPLE_COUNT);
    return 0;
}
