/* picture.h: what an update draws in the playfield, recorded first and drawn afterwards, and pictures on the way from
 * one of them to another, for smooth motion.
 *
 * Nothing here is part of the game: the game writes pictures and never reads them. */
#ifndef SKATE_RENDER_PICTURE_H
#define SKATE_RENDER_PICTURE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "skate/render/render.h"

enum {
    SLIDE_END = 256,       /* progress runs from 0, where a slide starts, to this */
    MAX_SLIDE_PIXELS = 32, /* what moves further in one update has jumped: ordinary moves reach 29 */
    MAX_PICTURE_ITEMS = 200,
    MAX_PICTURE_TEXTS = 8,
    PICTURE_TEXT_SIZE = 41
};

typedef enum item_kind {
    ITEM_SPRITE,
    ITEM_BEHIND, /* render_sprite_behind */
    ITEM_FILL,
    ITEM_TEXT
} item_kind_t;

typedef struct picture_item {
    uint32_t id;       /* the same from picture to picture; 0 never slides */
    uint8_t kind;      /* item_kind_t */
    int8_t direction;  /* < 0: mirrored */
    uint8_t color;     /* a fill's */
    uint8_t text;      /* its index in texts */
    int16_t x, y;      /* in the map; a text's on the screen */
    int16_t x2, y2;    /* a fill's other corner; what divides the camera for a sprite behind */
    int16_t origin_x;  /* A jump of the item's own reference point, added up over time: what x and y changed by */
    int16_t origin_y;  /* because of it is no motion. See slide_turn. */
    const sprite_t *sprite;
} picture_item_t;

typedef struct picture_text {
    const font_t *font;
    uint8_t length;
    uint8_t characters[PICTURE_TEXT_SIZE];
} picture_text_t;

typedef struct picture {
    const tile_set_t *set; /* NULL: no map, only black */
    tile_map_t map;        /* a copy: it may change after it was drawn */
    camera_t camera;
    picture_item_t items[MAX_PICTURE_ITEMS]; /* in drawing order */
    int count;
    picture_text_t texts[MAX_PICTURE_TEXTS];
    int text_count;
} picture_t;

typedef struct picture_recorder {
    picture_t pictures[3]; /* the last two finished ones and the one being recorded */
    uint8_t recording;
    uint8_t finished; /* 0 to 2 */
} picture_recorder_t;

/* From wherever things are on the screen to a picture. */
typedef struct slide {
    picture_t to;
    camera_t from_camera;
    int16_t from_x[MAX_PICTURE_ITEMS], from_y[MAX_PICTURE_ITEMS]; /* of the items of "to" */
    int16_t from_x2[MAX_PICTURE_ITEMS], from_y2[MAX_PICTURE_ITEMS]; /* a fill's */
} slide_t;

/* A cut: forgets the finished pictures. */
void picture_reset(picture_recorder_t *r);

/* Starts a picture, and drops one that was started but not ended. The map may be NULL if the set is. */
picture_t *picture_begin(picture_recorder_t *r, const tile_set_t *set, const tile_map_t *map, camera_t camera);

/* A full picture ignores further items. */
void picture_add(picture_t *p, const picture_item_t *item);
void picture_add_text(picture_t *p, const font_t *font, int x, int y, const uint8_t *characters, size_t length);
void picture_end(picture_recorder_t *r);

/* How many finished pictures there are: 0, 1 or 2. */
int picture_count(const picture_recorder_t *r);

/* The one finished last (0) or the one before it (1). picture_count says whether they exist. */
const picture_t *picture_finished(const picture_recorder_t *r, int updates_ago);

/* On the draw page, exactly as the original draws it. */
void picture_draw(const picture_t *p, renderer_t *r);

/* Everything stands where this picture has it. */
void slide_stay(slide_t *s, const picture_t *p);

/* Is this picture the one the slide ends on, as far as places go? */
bool slide_goes_to(const slide_t *s, const picture_t *p);

/* Changes course: what is at some place at this progress goes on from there to its place in "next". The update from
 * "current" to "next" decides what has jumped, or is new, and therefore is at its new place at once. */
void slide_turn(slide_t *s, int progress, const picture_t *current, const picture_t *next);

/* The playfield as it is at this progress, 0 to SLIDE_END, on the draw page. */
void slide_draw(const slide_t *s, renderer_t *r, int progress);

#endif
