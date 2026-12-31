#include "isle/game/saves.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "isle/game/dragons.h"
#include "isle/game/island_start.h"
#include "isle/game/land.h"
#include "isle/game/object_table.h"

enum {
    PATH_SIZE = 1024,
    OBJECT_BYTES = 44,
    OTHER_BYTES = 207, /* all but the objects */
    MOST_BYTES = OTHER_BYTES + MAX_OBJECTS * OBJECT_BYTES,
    LAST_FLAG = 4,
    LAST_LEVEL = 10,
    LAST_DIFFICULTY = 2,
    LAST_SONG = 5
};

/* What a file holds. */
typedef struct saved_game {
    uint8_t title[SAVE_TITLE_SIZE];
    int16_t island, object_count;
    object_t objects[MAX_OBJECTS + 1]; /* from 1 on */
    side_t sides[SIDES];
    plan_t plan;
    player_t players[SIDES];
    settings_t settings;
    int16_t turn;
} saved_game_t;

/* One pass over a file's bytes. The same functions read and write, so that both agree on the order. */
typedef struct stream {
    uint8_t *bytes;
    size_t at;
    bool writing;
} stream_t;

/* ---- numbers ---- */

static void pass_byte(stream_t *s, uint8_t *value)
{
    if (s->writing) {
        s->bytes[s->at] = *value;
    } else {
        *value = s->bytes[s->at];
    }

    s->at++;
}

static void pass_bytes(stream_t *s, uint8_t *values, int count)
{
    for (int i = 0; i < count; i++) {
        pass_byte(s, &values[i]);
    }
}

static void pass_small(stream_t *s, int8_t *value)
{
    uint8_t byte = (uint8_t)*value;

    pass_byte(s, &byte);
    *value = (int8_t)byte;
}

static void pass_bool(stream_t *s, bool *value)
{
    uint8_t byte = *value;

    pass_byte(s, &byte);
    *value = byte != 0;
}

static void pass_word(stream_t *s, int16_t *value)
{
    uint8_t bytes[2];

    extra_set_word(bytes, *value);
    pass_bytes(s, bytes, 2);
    *value = extra_word(bytes);
}

static void pass_long(stream_t *s, int32_t *value)
{
    uint8_t bytes[4];
    uint32_t number = 0;

    for (int i = 0; i < 4; i++) {
        bytes[i] = (uint8_t)((uint32_t)*value >> (8 * i));
    }

    pass_bytes(s, bytes, 4);

    for (int i = 0; i < 4; i++) {
        number |= (uint32_t)bytes[i] << (8 * i);
    }

    *value = (int32_t)number;
}

/* ---- the parts ---- */

static void pass_object(stream_t *s, object_t *o)
{
    pass_word(s, &o->x);
    pass_word(s, &o->y);
    pass_byte(s, &o->owner);
    pass_small(s, &o->kind);
    pass_small(s, &o->order);
    pass_word(s, &o->step_x);
    pass_word(s, &o->step_y);
    pass_word(s, &o->dest_x);
    pass_word(s, &o->dest_y);
    pass_byte(s, &o->mode);
    pass_word(s, &o->image);
    pass_word(s, &o->frame);
    pass_bool(s, &o->building);
    pass_small(s, &o->facing);
    pass_word(s, &o->full_hp);
    pass_word(s, &o->hp);
    pass_bytes(s, o->extra.bytes, OBJECT_EXTRA_SIZE);
    pass_word(s, &o->strength);
}

static void pass_side(stream_t *s, side_t *side)
{
    pass_word(s, &side->grow_limit);
    pass_word(s, &side->home_x);
    pass_word(s, &side->home_y);

    for (int i = 0; i < SIDE_KINDS; i++) {
        pass_word(s, &side->count[i]);
    }
}

static void pass_plan(stream_t *s, plan_t *plan)
{
    pass_word(s, &plan->free_posts);
    pass_word(s, &plan->next_attack);
    pass_word(s, &plan->poor_until);
    pass_word(s, &plan->spare1);
    pass_word(s, &plan->spare2);
    pass_bool(s, &plan->builder_out);
    pass_small(s, &plan->want_building);
    pass_small(s, &plan->want_unit);

    for (int i = 0; i < FAVORITES; i++) {
        pass_small(s, &plan->favorites[i]);
    }
}

static void pass_player(stream_t *s, player_t *p)
{
    pass_byte(s, &p->color);
    pass_byte(s, &p->level);
    pass_long(s, &p->money);
    pass_word(s, &p->income);
    pass_word(s, &p->spending);
    pass_word(s, &p->mill_bonus);
    pass_byte(s, &p->race);
}

static void pass_settings(stream_t *s, settings_t *settings)
{
    int16_t *words[] = {NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL};

    words[0] = &settings->humanity;
    words[1] = &settings->fights_won;
    words[2] = &settings->fights_lost;
    words[3] = &settings->level;
    words[4] = &settings->enemy_min_profit;
    words[5] = &settings->island_years;
    words[6] = &settings->game_years;
    words[7] = &settings->enemy_bonus;
    words[8] = &settings->difficulty;
    words[9] = &settings->song1;
    words[10] = &settings->song2;

    for (size_t i = 0; i < sizeof words / sizeof words[0]; i++) {
        pass_word(s, words[i]);
    }

    pass_bytes(s, settings->people_flag, PEOPLE_COUNT);
    pass_byte(s, &settings->dragon_wait);
    pass_byte(s, &settings->dragon_parry);
    pass_long(s, &settings->score);
    pass_bytes(s, settings->player_name, NAME_SIZE);
}

static size_t size_with(int object_count)
{
    return OTHER_BYTES + (size_t)object_count * OBJECT_BYTES;
}

/* False if the count does not fit the size, before anything of the objects is read. */
static bool pass_game(stream_t *s, saved_game_t *saved, size_t size)
{
    if (size < OTHER_BYTES) {
        return false;
    }

    pass_bytes(s, saved->title, SAVE_TITLE_SIZE);
    pass_word(s, &saved->island);
    pass_word(s, &saved->object_count);

    if (saved->object_count < 0 || saved->object_count > MAX_OBJECTS || size != size_with(saved->object_count)) {
        return false;
    }

    for (int i = 1; i <= saved->object_count; i++) {
        pass_object(s, &saved->objects[i]);
    }

    for (int i = 0; i < SIDES; i++) {
        pass_side(s, &saved->sides[i]);
    }

    pass_plan(s, &saved->plan);

    for (int i = 0; i < SIDES; i++) {
        pass_player(s, &saved->players[i]);
    }

    pass_settings(s, &saved->settings);
    pass_word(s, &saved->turn);
    return true;
}

/* ---- what the game can go on with ---- */

static bool is_within(int value, int first, int last)
{
    return value >= first && value <= last;
}

static bool object_is_good(const object_t *o)
{
    return object_kind_exists(o->kind) && object_mode_exists(o->mode) &&
           is_within(o->order, ORDER_NONE, ORDER_WAIT_ATTACK) && object_owner_fits(o->kind, o->owner) &&
           object_picture_fits(o->kind, o->image + o->frame);
}

static bool player_is_good(const player_t *p)
{
    return p->color <= LAST_FLAG && p->race <= RACE_AGILE;
}

static bool settings_are_good(const settings_t *s)
{
    for (int i = 0; i < PEOPLE_COUNT; i++) {
        if (s->people_flag[i] > LAST_FLAG) {
            return false;
        }
    }

    return is_within(s->level, 1, LAST_LEVEL) && is_within(s->difficulty, 0, LAST_DIFFICULTY) &&
           is_within(s->song1, 0, LAST_SONG) && is_within(s->song2, 0, LAST_SONG);
}

static bool game_is_good(const saved_game_t *saved)
{
    for (int i = 1; i <= saved->object_count; i++) {
        if (!object_is_good(&saved->objects[i])) {
            return false;
        }
    }

    for (int i = 0; i < FAVORITES; i++) {
        if (!is_within(saved->plan.favorites[i], KIND_MONK, KIND_SPY)) {
            return false;
        }
    }

    return is_within(saved->island, 1, LAST_ISLAND) && player_is_good(&saved->players[0]) &&
           player_is_good(&saved->players[1]) && settings_are_good(&saved->settings);
}

/* ---- files ---- */

/* SlotFileName, ISLE 1000:4f24 */
static void find_slot(const game_t *g, int slot, const char *ending, char path[PATH_SIZE])
{
    snprintf(path, PATH_SIZE, "%s/slot%d.%s", g->folder, slot, ending);
}

/* Up to so many bytes of a slot's file. */
static save_state_t read_slot(const game_t *g, int slot, uint8_t *bytes, size_t most, size_t *size)
{
    char path[PATH_SIZE];

    find_slot(g, slot, "sav", path);
    FILE *f = fopen(path, "rb");

    if (f == NULL) {
        return errno == ENOENT ? SAVE_MISSING : SAVE_BROKEN; /* Windows and DOS do not open a folder */
    }

    *size = fread(bytes, 1, most, f);
    fclose(f);
    return SAVE_READ;
}

static bool write_file(const char *path, const uint8_t *bytes, size_t size)
{
    FILE *f = fopen(path, "wb");

    if (f == NULL) {
        return false;
    }

    bool written = fwrite(bytes, 1, size, f) == size;

    if (fclose(f) != 0) {
        written = false;
    }

    return written;
}

/* Not every system renames over a file that is there. One that may not be written, and a folder, stay. */
static bool take_place(const char *from, const char *to)
{
    FILE *old = fopen(to, "rb");

    if (old != NULL) {
        fclose(old);
        old = fopen(to, "r+b");

        if (old == NULL) {
            return false;
        }

        fclose(old);
    }

    return rename(from, to) == 0 || (old != NULL && remove(to) == 0 && rename(from, to) == 0);
}

/* ---- to and from the game ---- */

static void take_from_game(saved_game_t *saved, const game_t *g, const uint8_t *title)
{
    memcpy(saved->title, title, SAVE_TITLE_SIZE);
    saved->island = g->island;
    saved->object_count = g->object_count;
    memcpy(saved->objects, g->objects, sizeof saved->objects);
    memcpy(saved->sides, g->sides, sizeof saved->sides);
    saved->plan = g->plan;
    memcpy(saved->players, g->players, sizeof saved->players);
    saved->settings = g->settings;
    saved->turn = g->turn;
}

static void put_into_game(game_t *g, const saved_game_t *saved)
{
    g->object_count = saved->object_count;
    memcpy(&g->objects[1], &saved->objects[1], (size_t)saved->object_count * sizeof g->objects[0]);
    memcpy(g->sides, saved->sides, sizeof saved->sides);
    g->plan = saved->plan;
    memcpy(g->players, saved->players, sizeof saved->players);
    g->settings = saved->settings;
    g->turn = saved->turn;
    objects_renew(g);
}

static void go_on(game_t *g, const saved_game_t *saved)
{
    island_start(g, saved->island);
    put_into_game(g, saved);
    images_color_side(&g->images, SET_COMPUTER, g->players[OWNER_COMPUTER].color);
    images_color_dragon(&g->images, OWNER_COMPUTER, g->players[OWNER_COMPUTER].color);
    images_color_side(&g->images, SET_PLAYER, g->players[OWNER_PLAYER].color);
    images_color_dragon(&g->images, OWNER_PLAYER, g->players[OWNER_PLAYER].color);
    g->mark_kind = 0;
    dragon_reset(g, OWNER_PLAYER);
    dragon_reset(g, OWNER_COMPUTER);
    dragons_send_home(g);
    land_rebuild(g);

    int length = g->settings.player_name[0] < NAME_SIZE ? g->settings.player_name[0] : NAME_SIZE - 1;

    memcpy(g->side_names[0], g->settings.player_name, (size_t)length + 1);
    g->side_names[0][0] = (uint8_t)length;
}

bool saves_write(const game_t *g, int slot, const uint8_t title[SAVE_TITLE_SIZE])
{
    static saved_game_t saved;
    static uint8_t bytes[MOST_BYTES];
    char fresh[PATH_SIZE], path[PATH_SIZE];
    stream_t stream = {NULL, 0, true};

    stream.bytes = bytes;
    take_from_game(&saved, g, title);

    if (!pass_game(&stream, &saved, size_with(g->object_count))) {
        return false;
    }

    find_slot(g, slot, "tmp", fresh);
    find_slot(g, slot, "sav", path);

    if (write_file(fresh, bytes, stream.at) && take_place(fresh, path)) {
        return true;
    }

    remove(fresh);
    return false;
}

save_state_t saves_describe(const game_t *g, int slot, uint8_t title[SAVE_TITLE_SIZE])
{
    size_t size;
    save_state_t state = read_slot(g, slot, title, SAVE_TITLE_SIZE, &size);

    if (state != SAVE_READ) {
        return state;
    }

    return size == SAVE_TITLE_SIZE && title[0] <= SAVE_TITLE_LENGTH ? SAVE_READ : SAVE_BROKEN;
}

save_state_t saves_read(game_t *g, int slot)
{
    static saved_game_t saved;
    static uint8_t bytes[MOST_BYTES + 1];
    stream_t stream = {NULL, 0, false};
    size_t size;
    save_state_t state = read_slot(g, slot, bytes, sizeof bytes, &size);

    if (state != SAVE_READ) {
        return state;
    }

    stream.bytes = bytes;

    if (!pass_game(&stream, &saved, size) || !game_is_good(&saved)) {
        return SAVE_BROKEN;
    }

    go_on(g, &saved);
    return SAVE_READ;
}
