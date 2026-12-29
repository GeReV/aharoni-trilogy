#include "tests/isle/c/trace_record.h"

typedef struct record {
    uint8_t *bytes;
    size_t size;
} record_t;

static void put(record_t *r, uint32_t value, int size)
{
    for (int i = 0; i < size; i++) {
        if (r->size < TRACE_RECORD_SIZE) {
            r->bytes[r->size] = (uint8_t)(value >> (8 * i));
        }

        r->size++;
    }
}

static void put8(record_t *r, int value)
{
    put(r, (uint32_t)value, 1);
}

static void put16(record_t *r, int value)
{
    put(r, (uint32_t)value, 2);
}

static void put32(record_t *r, int32_t value)
{
    put(r, (uint32_t)value, 4);
}

static void put_bytes(record_t *r, const uint8_t *bytes, int count)
{
    for (int i = 0; i < count; i++) {
        put8(r, bytes[i]);
    }
}

static void put_settings(record_t *r, const settings_t *s)
{
    put16(r, s->humanity);
    put16(r, s->fights_won);
    put16(r, s->fights_lost);
    put16(r, s->level);
    put16(r, s->enemy_min_profit);
    put16(r, s->island_years);
    put16(r, s->game_years);
    put16(r, s->enemy_bonus);
    put16(r, s->difficulty);
    put16(r, s->song1);
    put16(r, s->song2);
    put_bytes(r, s->people_flag, PEOPLE_COUNT);
    put8(r, s->dragon_wait);
    put8(r, s->dragon_parry);
    put32(r, s->score);
    put_bytes(r, s->player_name, NAME_SIZE);
}

/* 2690:2a48 to 2b11 */
static void put_main(record_t *r, const game_t *g)
{
    put8(r, g->enemy_alive);
    put8(r, g->debug_mode);
    put8(r, g->island_result);
    put8(r, 0);
    put32(r, g->money_shown);
    put16(r, g->nearest);
    put16(r, g->nearest_distance);
    put16(r, g->in_range);
    put16(r, g->touching);

    for (int i = 0; i < MESSAGE_LINES; i++) {
        put_bytes(r, g->message_lines[i], MESSAGE_WIDTH + 1);
    }

    put16(r, g->message_top);
    put8(r, g->pending.sound);
    put16(r, g->pending.priority);
    put8(r, 0);
    put_settings(r, &g->settings);
    put8(r, g->group_command);
    put8(r, g->target.fixed);
    put16(r, g->target.x);
    put16(r, g->target.y);
    put8(r, g->fire_at_target);
    put8(r, g->view_chasing);
    put8(r, 0);
    put16(r, g->enemy_people);
    put8(r, g->dragons_met);
    put_bytes(r, g->unused, UNUSED_BYTES);
    put8(r, g->any_reserve);
    put8(r, g->enemy_builds);
    put16(r, g->pointer_x);
    put16(r, g->pointer_y);
}

static void put_scores(record_t *r, const score_table_t *table)
{
    for (int i = 0; i < SCORE_ENTRIES; i++) {
        put32(r, table->entries[i].points);
        put_bytes(r, table->entries[i].name, SCORE_NAME_SIZE);
    }
}

static void put_land(record_t *r, const game_t *g)
{
    put16(r, g->view_x);
    put16(r, g->view_y);
    put16(r, g->map.height);
    put16(r, g->map.width);
    put16(r, g->map.width * g->map.height);
    put_bytes(r, g->map.cells, MAX_MAP_CELLS);
    put_bytes(r, g->build_count, MAX_MAP_CELLS);
    put_bytes(r, g->block_count, MAX_MAP_CELLS);
}

static void put_object(record_t *r, const object_t *o)
{
    put16(r, o->x);
    put16(r, o->y);
    put8(r, o->owner);
    put8(r, o->kind);
    put8(r, o->order);
    put16(r, o->step_x);
    put16(r, o->step_y);
    put16(r, o->dest_x);
    put16(r, o->dest_y);
    put8(r, o->mode);
    put16(r, o->image);
    put16(r, o->frame);
    put8(r, o->building);
    put8(r, o->facing);
    put16(r, o->full_hp);
    put16(r, o->hp);
    put_bytes(r, o->extra.bytes, OBJECT_EXTRA_SIZE);
    put16(r, o->strength);
}

static void put_plan(record_t *r, const plan_t *p)
{
    put16(r, p->free_posts);
    put16(r, p->next_attack);
    put16(r, p->poor_until);
    put16(r, p->spare1);
    put16(r, p->spare2);
    put8(r, p->builder_out);
    put8(r, p->want_building);
    put8(r, p->want_unit);

    for (int i = 0; i < FAVORITES; i++) {
        put8(r, p->favorites[i]);
    }

    put8(r, 0);
}

static void put_side(record_t *r, const side_t *side)
{
    put16(r, side->grow_limit);
    put16(r, side->home_x);
    put16(r, side->home_y);

    for (int i = 0; i < SIDE_KINDS; i++) {
        put16(r, side->count[i]);
    }
}

static void put_player(record_t *r, const player_t *p)
{
    put8(r, p->color);
    put8(r, p->level);
    put32(r, p->money);
    put16(r, p->income);
    put16(r, p->spending);
    put16(r, p->mill_bonus);
    put8(r, p->race);
}

static void put_dragon(record_t *r, const dragon_t *d)
{
    put16(r, d->speed_x);
    put16(r, d->speed_y);
    put16(r, d->dir_x);
    put16(r, d->dir_y);
    put16(r, d->last_dir_x);
    put16(r, d->last_dir_y);
    put16(r, d->x);
    put16(r, d->y);
    put16(r, d->height);
    put_bytes(r, d->trail, 8);
    put8(r, d->trail_pos);
    put8(r, d->phase);
    put8(r, d->wait);
    put8(r, d->counter);
    put8(r, d->facing);
    put8(r, d->state);
}

/* 2690:c780 to c85f */
static void put_engine(record_t *r, const game_t *g)
{
    put16(r, g->island);
    put16(r, g->last_created);
    put16(r, g->object_count);
    put16(r, 0);
    put8(r, g->game_speed);
    put8(r, g->fast_scrolls);
    put8(r, g->blink);
    put8(r, 0);
    put16(r, g->turn);
    put16(r, g->turn_mod24);
    put16(r, g->turn_mod4);
    put16(r, 0);

    for (int i = 0; i < SIDES; i++) {
        put_side(r, &g->sides[i]);
    }

    put_plan(r, &g->plan);

    for (int i = 0; i < SIDES; i++) {
        put_player(r, &g->players[i]);
    }

    put16(r, g->window.x1);
    put16(r, g->window.y1);
    put16(r, g->window.x2);
    put16(r, g->window.y2);

    for (int i = 0; i < SIDES; i++) {
        put_dragon(r, &g->dragons[i]);
    }
}

static void put_rest(record_t *r, const game_t *g)
{
    put8(r, g->mark_kind);
    put8(r, 0);
    put16(r, g->marked_unit);
    put8(r, g->renderer.draw_page);
    put8(r, g->renderer.shown_page);
    put(r, g->random_seed, 4);
    put8(r, g->mouse.key_control);
    put16(r, g->sound.track);
    put8(r, g->sound.music_on);
    put8(r, g->sound.effects_on);
    put8(r, g->sound.device);
    put16(r, g->sound.tick_enabled);
    put8(r, g->language);
    put8(r, g->detail_level);
    put16(r, g->cheat_level);
}

size_t trace_record_make(const game_t *g, game_place_t place, uint8_t bytes[TRACE_RECORD_SIZE])
{
    record_t r;

    r.bytes = bytes;
    r.size = 0;
    put8(&r, (int)place);
    put_main(&r, g);
    put_scores(&r, &g->scores);
    put_land(&r, g);

    for (int i = 0; i <= MAX_OBJECTS; i++) {
        put_object(&r, &g->objects[i]);
    }

    put_engine(&r, g);
    put_rest(&r, g);
    return r.size;
}
