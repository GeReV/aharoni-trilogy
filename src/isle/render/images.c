#include "isle/render/images.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    KEY_LIGHT = 0x4D, /* what a flag colour takes the place of */
    KEY_MIDDLE = 0x22,
    KEY_DARK = 0x1C,
    HIGHLIGHT = FLAG_COLORS - 1,
    FIRST_FOUNTAIN = 169, /* in a set */
    FOUNTAINS = 5,
    PLAYER_SKIN = 0xE9, /* four palette entries for each side: colors_set_side */
    COMPUTER_SKIN = 0xFC,
    SKIN_SHADES = 4,
    DRAGON_SETS = 3,
    DRAGON_TEMPLATES = FIRST_DRAGON_IMAGE + 2 * DRAGON_IMAGES,
    DRAGON_KEYS = 5
};

const uint8_t color_shades[FLAG_COLORS][3] = {
    {231, 188, 145}, {201, 164, 127}, {21, 20, 19}, {196, 160, 124}, {102, 59, 16}, {231, 231, 231},
};

/* The fountains of the file, then of each other set. eng_VariantShades, ISLE 2690:09c6 */
static const uint8_t variant_shades[SET_COUNT][3] = {{142, 184, 226}, {37, 44, 51}, {127, 164, 201}, {52, 88, 124}};

/* Three shades of a dragon's skin and two of its belly: in the file, then of each side. */
static const uint8_t dragon_keys[DRAGON_KEYS] = {0x4B, 0x20, 0x19, 0xB1, 0x86};
static const uint8_t dragon_shades[2][DRAGON_KEYS] = {{21, 20, 19, 177, 134}, {124, 88, 52, 177, 134}};

/* ---- copies ---- */

static size_t pixel_count(const sprite_t *sprites, int count)
{
    size_t total = 0;

    for (int i = 0; i < count; i++) {
        total += (size_t)sprites[i].view.width * (size_t)sprites[i].view.height;
    }

    return total;
}

/* Copies pictures with their pixels, which go to *pixels. Returns where the next pixels go. */
static uint8_t *copy_sprites(sprite_t *to, const sprite_t *from, int count, uint8_t *pixels)
{
    for (int i = 0; i < count; i++) {
        const image_view_t *view = &from[i].view;
        int width = view->width;

        to[i] = from[i];
        to[i].view.pixels = pixels;
        to[i].view.stride = width;

        for (int row = 0; row < view->height; row++) {
            memcpy(pixels, view->pixels + (size_t)row * (size_t)view->stride, (size_t)width);
            pixels += width;
        }
    }

    return pixels;
}

/* ---- paint ---- */

/* Colour i becomes map[i]. */
typedef struct color_map {
    uint8_t to[256];
} color_map_t;

static void map_init(color_map_t *map)
{
    for (int i = 0; i < 256; i++) {
        map->to[i] = (uint8_t)i;
    }
}

static void map_flag(color_map_t *map, uint8_t color)
{
    assert(color < FLAG_COLORS);
    map->to[KEY_LIGHT] = color_shades[color][0];
    map->to[KEY_MIDDLE] = color_shades[color][1];
    map->to[KEY_DARK] = color_shades[color][2];
}

/* The pixels of a copied picture, which are images->pixels. */
static uint8_t *pixels_of(const images_t *images, const sprite_t *sprite)
{
    return images->pixels + (sprite->view.pixels - images->pixels);
}

/* Paints where the template, a copied picture of the same size, has a colour that the map changes. */
static void paint(const images_t *images, const sprite_t *sprite, const sprite_t *template, const color_map_t *map)
{
    uint8_t *pixels = pixels_of(images, sprite);
    const uint8_t *keys = template->view.pixels;
    size_t count = pixel_count(sprite, 1);

    for (size_t i = 0; i < count; i++) {
        uint8_t color = map->to[keys[i]];

        if (color != keys[i]) {
            pixels[i] = color;
        }
    }
}

static sprite_t *first_of(images_t *images, image_set_t set)
{
    return &images->map[FIRST_SIDE_IMAGE + (int)set * SIDE_IMAGES];
}

void images_color_side(images_t *images, image_set_t set, uint8_t color)
{
    const sprite_t *templates = first_of(images, SET_TEMPLATES);
    const sprite_t *sprites = first_of(images, set);
    color_map_t map;

    assert(set != SET_TEMPLATES);
    map_init(&map);
    map_flag(&map, color);

    for (int i = 0; i < SIDE_IMAGES; i++) {
        paint(images, &sprites[i], &templates[i], &map);
    }
}

void images_color_dragon(images_t *images, int side, uint8_t color)
{
    const sprite_t *sprites = &images->extra[FIRST_DRAGON_IMAGE + side * DRAGON_IMAGES];
    const sprite_t *templates = &images->extra[DRAGON_TEMPLATES];
    /* The last template shares its place with the first picture of the extra groups. From then on the original looks there
     * for the colours to replace, and finds none of them: the last picture of a dragon keeps what it has. */
    int count = images->extra_loaded ? DRAGON_IMAGES - 1 : DRAGON_IMAGES;
    color_map_t map;

    assert(side >= 0 && side < 2);
    map_init(&map);
    map_flag(&map, color);

    for (int i = 0; i < DRAGON_KEYS; i++) {
        map.to[dragon_keys[i]] = dragon_shades[side][i];
    }

    for (int i = 0; i < count; i++) {
        paint(images, &sprites[i], &templates[i], &map);
    }
}

/* The fountains of each set but the player's have shades of their own. eng_ColourVariants, ISLE 1f50:2bba */
static void color_variants(images_t *images)
{
    for (int set = SET_COMPUTER; set < SET_COUNT; set++) {
        color_map_t map;
        map_init(&map);

        for (int i = 0; i < 3; i++) {
            map.to[variant_shades[0][i]] = variant_shades[set][i];
        }

        for (int i = FIRST_FOUNTAIN; i < FIRST_FOUNTAIN + FOUNTAINS; i++) {
            const sprite_t *sprite = &first_of(images, (image_set_t)set)[i];
            paint(images, sprite, sprite, &map);
        }
    }
}

/* Gives the computer's people the palette entries of their own skin. eng_ShiftSideColours, ISLE 1f50:2cfb */
static void shift_skin(images_t *images)
{
    const sprite_t *sprites = first_of(images, SET_COMPUTER);
    color_map_t map;

    map_init(&map);

    for (int i = 0; i < SKIN_SHADES; i++) {
        map.to[PLAYER_SKIN + i] = (uint8_t)(COMPUTER_SKIN + i);
    }

    for (int i = 0; i < SIDE_IMAGES; i++) {
        paint(images, &sprites[i], &sprites[i], &map);
    }
}

/* ---- the tables ---- */

/* IMAGE2.RSC has them in this order: a cloud, the corners of a window, the rest of the scenes, a shadow, a dragon. */
static void set_start_images(images_t *images, const assets_t *assets)
{
    const sprite_t *scenes = assets->sheets[SHEET_SCENES], *window = assets->sheets[SHEET_WINDOW];
    sprite_t *extra = images->extra;

    extra[0] = scenes[0];
    memcpy(&extra[1], window, 2 * sizeof *extra);
    memcpy(&extra[3], &scenes[1], 9 * sizeof *extra);
    extra[FIRST_DRAGON_IMAGE - 1] = assets->sheets[SHEET_DRAGON][0];
}

bool images_init(images_t *images, const assets_t *assets, char *error, size_t error_size)
{
    const sprite_t *units = assets->sheets[SHEET_UNITS], *dragon = &assets->sheets[SHEET_DRAGON][1];
    size_t size = SET_COUNT * pixel_count(units, SIDE_IMAGES) + DRAGON_SETS * pixel_count(dragon, DRAGON_IMAGES);

    memset(images, 0, sizeof *images);
    images->pixels = malloc(size);

    if (images->pixels == NULL) {
        snprintf(error, error_size, "not enough memory for the pictures in the colours of the sides");
        return false;
    }

    uint8_t *pixels = images->pixels;
    memcpy(images->map, assets->sheets[SHEET_MAP], FIRST_SIDE_IMAGE * sizeof *images->map);
    set_start_images(images, assets);

    for (int set = 0; set < SET_COUNT; set++) {
        pixels = copy_sprites(first_of(images, (image_set_t)set), units, SIDE_IMAGES, pixels);
    }

    for (int set = 0; set < DRAGON_SETS; set++) {
        pixels = copy_sprites(&images->extra[FIRST_DRAGON_IMAGE + set * DRAGON_IMAGES], dragon, DRAGON_IMAGES, pixels);
    }

    images_color_side(images, SET_HIGHLIGHTED, HIGHLIGHT);
    color_variants(images);
    shift_skin(images);
    images_color_dragon(images, 0, 0);
    return true;
}

void images_free(images_t *images)
{
    free(images->pixels);
    memset(images, 0, sizeof *images);
}

void images_load_extra(images_t *images, const assets_t *assets, extra_group_t group)
{
    static const sheet_id_t sheets[] = {SHEET_NEW_GAME, SHEET_TITLE, SHEET_BAR};
    sheet_id_t sheet = sheets[group];

    memset(&images->extra[FIRST_LOADED], 0, (EXTRA_COUNT - FIRST_LOADED) * sizeof *images->extra);
    memcpy(&images->extra[FIRST_LOADED], assets->sheets[sheet],
           (size_t)sheet_infos[sheet].sprite_count * sizeof *images->extra);
    images->extra_loaded = true;
}
