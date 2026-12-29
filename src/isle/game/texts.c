#include "isle/game/texts.h"

#include <assert.h>

#include "isle/render/island.h"

enum {
    KINDS = KIND_LONG_BOW - KIND_PEASANT + 1,
    ORDERS = ORDER_WAIT_ATTACK + 1
};

/* All by language. Hebrew is stored as it stands on the screen, the last letter first, in code page 862. */

/* lng_Messages, ISLE 2690:1034 */
static const char *const messages[2][MESSAGE_COUNT] = {
    {"destroyed.",
     "You cannot build here",
     ("Money is running out. Peopl"
      "e are starving."),
     "Report",
     "Exit",
     "Next",
     "Load game",
     "Save game",
     "Ruin",
     "Quit",
     "healed.",
     ("Your men have found an oil "
      "fountain."),
     ("Your men have found a heali"
      "ng fountain."),
     "Enter game description:",
     "- Empty -",
     "Pick:",
     "Disk write error.",
     "Disk read error.",
     "Yes",
     "No ",
     "Quit ? So soon ?",
     "Land use",
     "Options",
     "Map",
     "Time bonus: ",
     "Sworplay skill: ",
     "Humanity bonus: ",
     "Score so far: ",
     "You won the battle",
     "The island is yours",
     "The battle is lost",
     "You have failed",
     "New game",
     "Enter your name:",
     "Pick your flag:",
     "Pick race:",
     "Level of difficulty:",
     "In the 35th year",
     ("of the last emperor of the "
      "Dragon Isles"),
     ("Huge armies came from the w"
      "est"),
     "and invaded the Isles",
     "Udi Aharoni",
     "Yuval Aharoni",
     ("original music: Roy Bar-Hai"
      "m"),
     "Israel '93",
     "History",
     "Sounds On/Off",
     "Music On/Off",
     "Fast scrolls",
     "Slow scrolls",
     "Turbo time",
     "Normal time",
     "The end",
     "$ looted.",
     ("The enemy is about to attac"
      "k..."),
     ("The battle has lasted more "
      "than 400 years...")},
    {".\221\230\204\220",
     ".\217\200\213 \232\205\220\201\214 \230\205\221\200",
     ".\214\206\200 \223\221\213\204",
     "\201\226\216 \207\"\205\203",
     " \223\205\221",
     "\204\200\214\204",
     "\227\207\231\216 \232\220\211\222\210",
     "\227\207\231\216 \232\230\211\216\231",
     "\221\205\230\204",
     "\227\207\231\216\204\216 \204\200\211\226\211",
     "\200\224\230\232\204",
     ".\210\224\220 \217\211\211\222\216 \204\214\202\232\204",
     ".\200\224\230\216 \217\211\211\222\216 \204\214\202\232\204",
     ":\227\207\231\216\204 \230\205\200\232",
     "- \227\211\230 -",
     ":\230\207\201",
     ".\217\220\205\213\214 \204\231\211\202\201 \204\214\227\232",
     ".\217\220\205\213\214 \204\231\211\202\201 \204\214\227\232",
     "\217\213",
     "\200\214",
     "? \207\205\210\201 ? \227\207\231\216\204\216 \204\200\211\226\211",
     "\204\216\203\200",
     "\210\211\230\224\232",
     "\204\224\216",
     " :\217\216\206 \221\205\220\205\201",
     " :\211\201\230\227 \230\231\205\213",
     " :\232\205\211\220\216\205\204 \221\205\220\205\201",
     " :\232\205\203\205\227\220 \213\"\204\221",
     "! \201\230\227\201 \232\207\226\211\220",
     ".\212\211\203\211\201 \211\200\204",
     "\201\230\227\201 \232\203\221\224\204",
     "\212\232\216\211\231\216\201 \232\214\231\213\220",
     "\231\203\207 \227\207\231\216",
     ":\212\216\231",
     ":\214\202\203 \230\207\201",
     ":\222\206\202 \230\207\201",
     ":\211\231\205\227 \232\216\230",
     ("\217\205\227\230\203\204 \211\211\200 \214\231 \217\205\230\207\200\204 \230\221\211\227\214 "
      "35-\204 \204\220\231\201"),
     "\201\230\222\216\204\216 \232\205\200\201\226 \205\200\226\211",
     "\221\205\220\211\227\205\200\204 \232\200 \205\226\207",
     "\217\205\227\230\203\204 \211\211\200\214 \205\222\211\202\204\205",
     "\211\220\205\230\204\200 \211\203\205\200",
     "\211\220\205\230\204\200 \214\201\205\211",
     "\215\211\211\207-\230\201 \211\222\205\230 :\232\211\230\205\227\216 \204\227\211\206\205\216",
     "'93 \214\200\230\231\211",
     "\204\211\230\205\210\221\211\204",
     "\232\205\214\205\227",
     "\204\227\211\206\205\216",
     "\232\205\230\211\204\216 \232\205\214\211\202\216",
     "\232\205\211\210\211\200 \232\205\214\211\202\216",
     "\205\201\230\205\210 \217\216\206",
     "\214\211\202\230 \217\216\206",
     "- \223\205\221 -",
     "$ :\204\230\211\210\204\216 \214\214\231",
     "...\223\211\227\232\204\214 \203\216\205\222 \201\211\205\200\204",
     "...\204\220\231 400 \212\231\216\220 \230\201\213 \201\230\227\204"}};

/* lng_Stories, ISLE 2690:1d4c. Rows of 27 characters. */
static const char *const stories[2][STORY_COUNT] = {
    {("      One by one the Dragon"
      "Isles fell and  an  ancient"
      "and  peaceful  nation   has"
      "disappeared    without    a"
      "trace. Almost. A handful of"
      "survivors managed to  reach"
      "the mainland...            "),
     ("   ...The defeat  gave  the"
      "enemy time to rearrange his"
      "forces   and   his   armies"
      "stormed through your realm."
      "This time, without leaving "
      "a trace.                   "),
     ("  ...They stormed the Isles"
      "and layed waste the land..."),
     ("  ...Until one day a leader"
      "emerged among the survivors"
      "and set sail with all  that"
      "was left of the once  great"
      "people. On the dawn of  the"
      "30th day they have  reached"
      "Comodo island...           "),
     ("   ...You have taken Comodo"
      "Island but this is only the"
      "beginning.  Word   of   the"
      "rebellion  has  spread  far"
      "and wide and the  enemy  is"
      "now well prepared for you.."),
     ("...Another island is  yours"
      "and your power grows strong"
      "but the  enemy  grows  even"
      "stronger...                "),
     ("...You have gone far. You  "
      "have reached the Hirkani   "
      "capital island...          "),
     ("...The Hirkani  capital  is"
      "in ruins. Only the Simmerni"
      "and Gayana now hold against"
      "you...                     "),
     (" ...Your power  grows  ever"
      "strong and your realm grows"
      "larger.  What  a  pity   it"
      "Would be, to end it all now"),
     ("...The Simmerni  people  is"
      "destroyed. The  only  enemy"
      "left  is  the  Gayana.  And"
      "what an enemy it is...     "),
     ("         ...Your skills are"
      "formidable indeed  to  have"
      "come so far. But  the  real"
      "battle is still ahead...   "),
     (" ...The  final  battle  has"
      "come. All you have  against"
      "all you want  will  be  the"
      "stakes...                  "),
     (" ...The Isles are yours and"
      "your   name   shall    live"
      "forever,  Emperor  of   the"
      "Dragon Isles.              "
      "                           "
      "          THE END          "),
     ("  ...Until one day a leader"
      "emerged among the survivors"
      "and set sail with all  that"
      "was left of the once  great"
      "people. On the dawn of  the"
      "30th day they have  reached"
      "Comodo island...           ")},
    {("\205\227\207\216 \215\211\231\214\205\224\204 \232\205\200\201\226\204...     "
      " ...\204\216\203\200\204 \211\220\224 \214\222\216 \204\216\214\231 \204\216\205\200"
      "\207\211\214\226\204 \215\211\214\205\226\211\220 \225\216\205\227 .\210\222\216\213..."
      "             ...\232\231\201\211\214 \207\205\230\201\214"),
     ("\217\216\206 \201\211\205\200\214 \204\227\211\220\222\204 \204\221\205\201\232\204... "
      "\205\224\210\231  \205\211\232\205\200\201\226\205 \205\207\205\213 \232\200 \206\213\230\214"
      "\230\211\232\205\204\214 \211\214\201 ,\215\222\224\204 .\212\232\213\214\216\216 \232\200"
      "                .\210\211\214\224\205 \203\211\230\231"),
     ("\205\230\211\200\231\204\205 \215\211\211\200\204 \214\222 \205\230\222\232\221\204 \215\204 "
      "    ...\215\204\211\230\207\200 \221\230\204\205 \217\201\230\205\207 \227\230"),
     ("\202\211\204\220\216 \215\227 \203\207\200 \215\205\211\231 \203\222...    "
      "\232\211\230\200\231 \232\200 \223\221\200 ,\215\211\214\205\226\211\220\204 \217\211\201\216"
      "\211\211\200 \230\201\222\214 \204\230\206\207 \202\211\214\224\204\205 \204\210\211\214\224\204"
      "\215\211\231\205\214\231\204 \215\205\211\204 \230\207\231 \215\222 .\217\205\227\230\203\204"
      "      ...\205\203\205\216\205\227 \211\200\201 \205\232\207\220 \215\204"),
     ("\211\204\205\206 \212\200 \231\201\213\220 \205\203\205\216\205\227 \211\200\204... "
      "\203\230\216\204  \214\222 \232\205\222\211\203\211\204 .\204\214\207\232\204\204 \227\230"
      "\230\201\213  \204\201\211\201\221\204 \211\216\222\205 \205\210\231\224\232\204 \230\201\213"
      "   ...\212\200\205\201 \232\200\230\227\214 \215\216\226\222 \205\220\211\213\204"),
     ("\212\207\205\213\205 \212\211\203\211\214 \214\224\220 \211\200 \203\205\222...  "
      "\230\232\205\211 \203\205\222 \215\226\222\232\216 \201\211\205\200\204 \212\200 \214\203\202"
      "        ...\214\206\205\200\205 \212\214\205\204 \217\216\206\204\205"),
     (".\232\213\214 \205\227\211\207\230\204 \212\211\231\205\201\211\213...     "
      "\211\220\227\230\211\211\204\204   \215\222\204  \232\230\211\201\214  \232\222\202\204"
      "           ...\217\205\230\207\200\204 \215\206\205\222\216\205"),
     (".\204\201\230\207\205\204 \215\211\211\220\227\230\211\204\204 \232\230\211\201...  "
      "\215\211\203\216\205\222 \204\220\200\211\200\202\205 \215\211\211\220\230\216\211\221\204 \227\230"
      "               ...\232\222\213 \212\213\230\203\201"),
     ("\214\213\213 \214\205\203\202\214 \212\211\231\216\216 \212\207\205\213...    "
      "\204\216\213  .\201\207\230\232\204\214 \204\213\211\231\216\216 \212\232\213\214\216\216\231"
      "\214\213\204  \232\200  \203\201\200\214  ,\204\211\204\211 \204\206 \214\201\207"
      "                   ...\205\211\231\213\222"),
     ("\227\230 .\231\230\205\202 \211\220\230\216\211\221\204 \215\222\204...    "
      "\201\211\231\204\214   \205\230\232\205\220  \204\220\200\211\200\202\204  \211\220\201"
      "                   ...\204\216\207\214\216"),
     ("\210\214\207\204\201 \215\211\231\230\216 \202\211\204\220\216\213 \212\230\231\205\213..."
      "\201\230\227\204  \212\200  .\215\205\214\204  \203\222 \232\222\202\204 \215\200"
      "         ...\214\211\207\232\216 \227\230 \211\232\211\216\200\204"),
     (".\222\211\202\204 \217\205\230\207\200\204 \201\230\227\204...       "
      "\204\222\230\213\204\204  \232\222\231  -  \215\205\214\213 \205\200 \214\213\204"
      "                   ...\204\222\211\202\204"),
     ("\230\213\206\211 \212\216\231\205 ,\212\214\231 \215\211\211\200\204....   "
      "     .\217\205\227\230\203\204 \211\211\200 \230\221\211\227 ,\207\226\220\214"
      "                           "
      "            \223\205\221            "),
     ("\202\211\204\220\216 \215\227 \203\207\200 \215\205\211\231 \203\222...    "
      "\232\211\230\200\231 \232\200 \223\221\200 ,\215\211\214\205\226\211\220\204 \217\211\201\216"
      "\211\211\200 \230\201\222\214 \204\230\206\207 \202\211\214\224\204\205 \204\210\211\214\224\204"
      "\215\211\231\205\214\231\204 \215\205\211\204 \230\207\231 \215\222 .\217\205\227\230\203\204"
      "      ...\205\203\205\216\205\227 \211\200\201 \205\232\207\220 \215\204")}};

/* KindNames, ISLE 2690:031a, and KindNamesHeb, ISLE 2690:04e2 */
static const char *const kind_names[2][KINDS] = {
    {"Peasant",       "Monk",     "Swordsmen",      "Cavalry",  "Archer",       "Ninja",        "Elephant",
     "Battering ram", "Spy",      "Peasant's home", "Monestry", "Knights bar.", "Archer bar.",  "Secret service",
     "Stables",       "Tower",    "Statue",         "Temple",   "Wind mill",    "Oil Fountain", "Healing fountain",
     "Castle",        "Fortress", "Long Bow"},
    {"\230\213\211\200",
     "\230\211\206\220",
     "\230\211\201\200",
     "\231\230\224",
     "\232\231\227",
     "\204'\202\220\211\220",
     "\214\211\224",
     "\207\205\202\220 \214\211\200",
     "\230\211\211\221",
     "\215\211\230\213\211\200 \232\211\201",
     "\230\206\220\216",
     "\215\211\230\211\201\200 \204\220\207\216",
     "\215\211\232\231\227 \204\220\207\216",
     "\211\200\231\207 \232\205\230\231",
     "\232\205\205\230\205\200",
     "\214\203\202\216",
     "\217\205\207\226\220 \230\222\231",
     "\231\203\227\216",
     "\207\205\230 \232\220\207\210",
     "\210\224\220 \217\211\211\222\216",
     "\215\211\211\207\204 \217\211\211\222\216",
     "\204\230\211\210",
     "\230\226\201\216",
     "+\232\231\227"}};

/* IslandNames, ISLE 2690:061a, and IslandNamesHeb, ISLE 2690:06ec */
static const char *const island_names[2][ISLAND_COUNT] = {
    {"Comodo island", "Gemini Isles", "Hoove Island", "Ram's bay", "Snow Isles", "Dragon Island", "Palatin Island",
     "Ivory Island", "Isle of Wight", "?"},
    {"\205\203\205\216\205\227", "\215\211\216\205\200\232\204 \211\211\200", "\204\221\230\224\204 \211\200",
     "\214\211\200\204 \225\230\224\216", "\202\214\231\204 \211\211\200", "\217\205\227\230\203\204 \211\200",
     "\204\200\230\216\204 \211\200", "\201\204\220\231\204 \211\200", "\217\211\210\200\214\200\224\204", "?"}};

/* OrderNames, ISLE 2690:07d6 */
static const char *const order_names[2][ORDERS] = {
    {"No order", "Build", "Work", "Attack", "Defend", "Follow", "Go", "Go", "Train", "Pray", "GoSettle", "Waitattack"},
    {"\211\231\224\205\207", " \204\220\201", "\203\205\201\222", "\223\227\232\204", " \217\202\204",
     "\217\205\213\204", " \222\205\220", " \222\205\220", "\211\230\211 \232\203\216\222", "\214\214\224\232\204", "?",
     "\217\205\213\204"}};

/* lng_SetLanguage, ISLE 22df:003d */
static const char *const people_names[2][PEOPLE_COUNT] = {{"Iliani", "Hirkani", "Simmerni", "Gayana"},
                                                          {"\211\220\200\211\214\211\200",
                                                           "\211\220\227\230\211\211\204", "\211\220\230\216\211\221",
                                                           "\204\220\200\211\200\202"}};

/* In the original's code. In Hebrew a number stands before its label. */
static const char *const labels[LABEL_COUNT][2] = {
    [LABEL_ARMY] = {"Army     :", " :      \200\201\226"},
    [LABEL_PEASANTS] = {"Peasants :", " :   \215\211\230\213\211\200"},
    [LABEL_MONKS] = {"Monks    :", " :   \215\211\230\211\206\220"},
    [LABEL_POTENTIAL] = {"Potential:", "$: \230\205\226\211 \207\205\213"},
    [LABEL_YEARLY] = {"Yearly income and expenses:",
                      " \232\205\211\232\220\231 \232\205\200\226\205\204\205 \232\205\221\220\213\204"},
    [LABEL_CROPS] = {"Crops:", "$ : \214\205\201\211"},
    [LABEL_MILLS] = {"Mills:", "$ :\232\205\220\207\210"},
    [LABEL_OIL] = {"Oil  :", "$ :  \210\224\220"},
    [LABEL_TOTAL_INCOME] = {"Total income:", "$ : \232\205\221\220\213\204 \213\"\204\221"},
    [LABEL_EXPENSES] = {"Expenses    :", "$ : \232\205\200\226\205\204 \213\"\204\221"},
    [LABEL_PROFITS] = {"Profits     :", "$ :        \207\205\205\230"},
    [LABEL_SIZE] = {"Size    :", ":      \207\210\231"},
    [LABEL_FERTILE] = {"Fertile :", ": \204\230\205\224 \207\210\231"},
    [LABEL_FREE] = {"Free    :", ": \211\205\220\224 \207\210\231"},
    [LABEL_POPULATION] = {"Population:", ": \204\211\221\205\214\213\205\200"},
    [LABEL_RESOURCES] = {"Resources:", ":\222\201\210 \232\205\230\226\205\200"},
    [LABEL_DAMAGE] = {"Damage  :", ":   \227\206\220"},
    [LABEL_ARMOR] = {"Armor   :", ": \217\205\211\230\231"},
    [LABEL_STRENGTH] = {"Strength:", ":   \207\205\213"},
    [LABEL_LEVEL] = {"Level   : ", ":   \204\216\230"},
    [LABEL_SHOOTING_POST] = {"Order: defend castle", "\211\230\211 \232\203\216\222 : \204\203\205\227\224"},
    [LABEL_ORDER] = {"Order: ", " : \204\203\205\227\224"},
    [LABEL_LET_GO] = {"Let go", "\230\230\207\231"},
    [LABEL_DEFENSE] = {"Defense :", ": \217\205\202\211\216"},
    [LABEL_UPKEEP] = {"Maint.  : ", "$ :\204\227\205\206\207\232"},
};

const char *text_message(language_t language, int number)
{
    assert(number >= 1 && number <= MESSAGE_COUNT);
    return messages[language][number - 1];
}

const char *text_story(language_t language, int number)
{
    assert(number >= 1 && number <= STORY_COUNT);
    return stories[language][number - 1];
}

const char *text_kind(language_t language, int kind)
{
    return kind >= KIND_PEASANT && kind <= KIND_LONG_BOW ? kind_names[language][kind - KIND_PEASANT] : "";
}

const char *text_island(language_t language, int island)
{
    assert(island >= 1 && island <= ISLAND_COUNT);
    return island_names[language][island - 1];
}

const char *text_order(language_t language, int order)
{
    return order >= 0 && order < ORDERS ? order_names[language][order] : "";
}

const char *text_people(language_t language, int people)
{
    assert(people >= 1 && people <= PEOPLE_COUNT);
    return people_names[language][people - 1];
}

const char *text_label(language_t language, label_t label)
{
    return labels[label][language];
}
