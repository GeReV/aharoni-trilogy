/* texts.h: what the game says, in English and in Hebrew. */
#ifndef ISLE_GAME_TEXTS_H
#define ISLE_GAME_TEXTS_H

enum {
    MESSAGE_COUNT = 56,
    STORY_COUNT = 14,
    PEOPLE_COUNT = 4,
    STORY_WIDTH = 27
};

typedef enum language {
    ENGLISH,
    HEBREW
} language_t;

/* The words of windows that the original has in its code. */
typedef enum label {
    LABEL_ARMY,
    LABEL_PEASANTS,
    LABEL_MONKS,
    LABEL_POTENTIAL,
    LABEL_YEARLY,
    LABEL_CROPS,
    LABEL_MILLS,
    LABEL_OIL,
    LABEL_TOTAL_INCOME,
    LABEL_EXPENSES,
    LABEL_PROFITS,
    LABEL_SIZE,
    LABEL_FERTILE,
    LABEL_FREE,
    LABEL_POPULATION,
    LABEL_RESOURCES,
    LABEL_DAMAGE,
    LABEL_ARMOR,
    LABEL_STRENGTH,
    LABEL_LEVEL,
    LABEL_SHOOTING_POST,
    LABEL_ORDER,
    LABEL_LET_GO,
    LABEL_DEFENSE,
    LABEL_UPKEEP,
    LABEL_COUNT
} label_t;

/* number: 1 to MESSAGE_COUNT, as in the original */
const char *text_message(language_t language, int number);

/* number: 1 to STORY_COUNT. Rows of STORY_WIDTH characters without an end of line. */
const char *text_story(language_t language, int number);

/* "" for a kind without a name */
const char *text_kind(language_t language, int kind);

/* island: 1 to 10 */
const char *text_island(language_t language, int island);

const char *text_order(language_t language, int order);

/* people: 1 to PEOPLE_COUNT */
const char *text_people(language_t language, int people);

const char *text_label(language_t language, label_t label);

#endif
