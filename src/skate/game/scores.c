#include "skate/game/scores.h"

#include <stdio.h>
#include <string.h>

#include "skate/game/text.h"

void scores_clear(score_table_t *table)
{
    memset(table, 0, sizeof *table);
    for (int i = 1; i <= SCORE_ENTRIES; i++) {
        table->names[i][0] = NAME_SIZE - 1;
        memset(&table->names[i][1], ' ', NAME_SIZE - 1);
    }
}

bool scores_load(score_table_t *table, const char *path)
{
    uint8_t bytes[SCORE_FILE_SIZE];
    FILE *f = fopen(path, "rb");

    scores_clear(table);
    if (f == NULL) {
        return false;
    }
    size_t got = fread(bytes, 1, sizeof bytes, f);
    fclose(f);
    if (got != sizeof bytes) {
        return false;
    }
    for (int i = 1; i <= SCORE_ENTRIES; i++) {
        const uint8_t *entry = &bytes[(size_t)(i - 1) * 14];
        table->scores[i] = (int32_t)((uint32_t)entry[0] | (uint32_t)entry[1] << 8 | (uint32_t)entry[2] << 16 |
                                     (uint32_t)entry[3] << 24);
        table->names[i][0] = NAME_SIZE - 1;
        memcpy(&table->names[i][1], entry + 4, NAME_SIZE - 1);
    }
    return true;
}

bool scores_save(const score_table_t *table, const char *path)
{
    uint8_t bytes[SCORE_FILE_SIZE];

    for (int i = 1; i <= SCORE_ENTRIES; i++) {
        uint8_t *entry = &bytes[(size_t)(i - 1) * 14];
        uint32_t score = (uint32_t)table->scores[i];
        for (int b = 0; b < 4; b++) {
            entry[b] = (uint8_t)(score >> (8 * b));
        }
        memcpy(entry + 4, &table->names[i][1], NAME_SIZE - 1);
    }
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        return false;
    }
    bool ok = fwrite(bytes, 1, sizeof bytes, f) == sizeof bytes;
    if (fclose(f) != 0) {
        ok = false;
    }
    return ok;
}

void scores_text(uint8_t text[SCORE_TEXT_SIZE], int32_t score)
{
    char digits[16];
    snprintf(digits, sizeof digits, "%7ld", (long)score);
    text_set(text, SCORE_TEXT_SIZE, digits);
}
