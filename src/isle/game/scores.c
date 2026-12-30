#include "isle/game/scores.h"

#include <stdio.h>
#include <string.h>

#include "isle/game/repairs.h"

enum {
    POINTS_SIZE = 4,
    ENTRY_SIZE = POINTS_SIZE + SCORE_NAME_SIZE
};

/* ---- the file's form, which is also the original's memory ---- */

static int32_t get_points(const uint8_t *bytes)
{
    uint32_t value = 0;

    for (int i = 0; i < POINTS_SIZE; i++) {
        value |= (uint32_t)bytes[i] << (8 * i);
    }

    return (int32_t)value;
}

static void get_entry(score_t *entry, const uint8_t *bytes)
{
    entry->points = get_points(bytes);
    memcpy(entry->name, bytes + POINTS_SIZE, SCORE_NAME_SIZE);
}

static void put_entry(uint8_t *bytes, const score_t *entry)
{
    for (int i = 0; i < POINTS_SIZE; i++) {
        bytes[i] = (uint8_t)((uint32_t)entry->points >> (8 * i));
    }

    memcpy(bytes + POINTS_SIZE, entry->name, SCORE_NAME_SIZE);
}

/* ---- the file ---- */

static void clear(score_table_t *table, language_t language)
{
    const char *nobody = text_message(language, 15);
    size_t length = strlen(nobody);

    memset(table, 0, sizeof *table);

    for (int i = 0; i < SCORE_ENTRIES; i++) {
        table->entries[i].name[0] = (uint8_t)length;
        memcpy(&table->entries[i].name[1], nobody, length);
    }
}

scores_state_t scores_load(score_table_t *table, const char *path, language_t language)
{
    uint8_t bytes[SCORE_FILE_SIZE + 1];
    FILE *f = fopen(path, "rb");

    clear(table, language);

    if (f == NULL) {
        return SCORES_MISSING;
    }

    size_t size = fread(bytes, 1, sizeof bytes, f);

    fclose(f);

    if (size != SCORE_FILE_SIZE) {
        return SCORES_FOREIGN;
    }

    for (int i = 0; i < SCORE_ENTRIES; i++) {
        get_entry(&table->entries[i], &bytes[(size_t)i * ENTRY_SIZE]);
    }

    return SCORES_READ;
}

bool scores_save(const score_table_t *table, const char *path)
{
    uint8_t bytes[SCORE_FILE_SIZE];

    for (int i = 0; i < SCORE_ENTRIES; i++) {
        put_entry(&bytes[(size_t)i * ENTRY_SIZE], &table->entries[i]);
    }

    FILE *f = fopen(path, "wb");

    if (f == NULL) {
        return false;
    }

    bool written = fwrite(bytes, 1, sizeof bytes, f) == sizeof bytes;

    if (fclose(f) != 0) {
        written = false;
    }

    return written;
}

/* ---- a new line ---- */

static uint8_t low_byte(int16_t value)
{
    return (uint8_t)((uint16_t)value & 0xFF);
}

static uint8_t high_byte(int16_t value)
{
    return (uint8_t)((uint16_t)value >> 8);
}

static int16_t word_of(uint8_t low, uint8_t high)
{
    return (int16_t)(uint16_t)(low | high << 8);
}

/* The variables before the original's table, 2690:2b01 to 2b11, as one more line of it. */
static void get_line_before(const game_t *g, score_t *entry)
{
    uint8_t bytes[ENTRY_SIZE];

    bytes[0] = high_byte(g->enemy_people);
    bytes[1] = g->dragons_met;
    memcpy(&bytes[2], g->unused, UNUSED_BYTES);
    bytes[2 + UNUSED_BYTES] = g->any_reserve;
    bytes[3 + UNUSED_BYTES] = g->enemy_builds;
    bytes[4 + UNUSED_BYTES] = low_byte(g->pointer_x);
    bytes[5 + UNUSED_BYTES] = high_byte(g->pointer_x);
    bytes[6 + UNUSED_BYTES] = low_byte(g->pointer_y);
    bytes[7 + UNUSED_BYTES] = high_byte(g->pointer_y);
    get_entry(entry, bytes);
}

static void set_line_before(game_t *g, const score_t *entry)
{
    uint8_t bytes[ENTRY_SIZE];

    put_entry(bytes, entry);
    g->enemy_people = word_of(low_byte(g->enemy_people), bytes[0]);
    g->dragons_met = bytes[1];
    memcpy(g->unused, &bytes[2], UNUSED_BYTES);
    g->any_reserve = bytes[2 + UNUSED_BYTES];
    g->enemy_builds = bytes[3 + UNUSED_BYTES];
    g->pointer_x = word_of(bytes[4 + UNUSED_BYTES], bytes[5 + UNUSED_BYTES]);
    g->pointer_y = word_of(bytes[6 + UNUSED_BYTES], bytes[7 + UNUSED_BYTES]);
}

static void set_name(uint8_t to[SCORE_NAME_SIZE], const uint8_t *name)
{
    size_t length = name[0] < SCORE_NAME_SIZE ? name[0] : SCORE_NAME_SIZE - 1;

    to[0] = (uint8_t)length;
    memcpy(&to[1], &name[1], length);
}

bool scores_add(game_t *g, int32_t points, const uint8_t *name)
{
    score_t lines[SCORE_ENTRIES + 1]; /* from 1 on the table's, 0 what is before it */
    int place = SCORE_ENTRIES;
    int first = repair_is_on(g, REPAIR_BEST_SCORE) ? 1 : 0; /* the original does not stop at the table's (defect 3) */

    get_line_before(g, &lines[0]);
    memcpy(&lines[1], g->scores.entries, sizeof g->scores.entries);

    while (place >= first && lines[place].points < points) {
        place--;
    }

    /* Before lines[0] the original finds the player's name from its 10th character on, which is more than any score. */
    if (place == SCORE_ENTRIES) {
        return false;
    }

    place++;

    for (int i = SCORE_ENTRIES; i > place; i--) {
        lines[i] = lines[i - 1];
    }

    set_name(lines[place].name, name);
    lines[place].points = points;
    memcpy(g->scores.entries, &lines[1], sizeof g->scores.entries);
    set_line_before(g, &lines[0]);
    return true;
}
