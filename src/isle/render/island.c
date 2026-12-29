#include "isle/render/island.h"

#include "isle/render/images.h"

bool object_kind_exists(int kind)
{
    return kind >= KIND_GONE && kind <= KIND_HEALING && kind != 1 && kind != 12 && kind != 15 && kind != 16;
}

bool object_mode_exists(int mode)
{
    return mode >= MODE_BUZZER && mode <= MODE_OBSTACLE && mode != 1 && mode != 10;
}

bool object_owner_fits(int kind, int owner)
{
    return owner == OWNER_PLAYER || owner == OWNER_COMPUTER || (owner == OWNER_NOBODY && kind < KIND_SHIP);
}

int object_picture_limit(int kind)
{
    bool is_unit = kind >= KIND_PEASANT && kind <= KIND_SPY;

    /* A unit is also drawn highlighted, with the picture so many further on. */
    return is_unit ? IMAGE_COUNT - SET_HIGHLIGHTED * SIDE_IMAGES : IMAGE_COUNT;
}

bool object_picture_fits(int kind, int picture)
{
    return kind <= KIND_FREE || (picture >= 0 && picture < object_picture_limit(kind));
}

int16_t extra_word(const uint8_t bytes[2])
{
    int word = bytes[0] | bytes[1] << 8;

    return (int16_t)(word < 0x8000 ? word : word - 0x10000);
}

void extra_set_word(uint8_t bytes[2], int16_t value)
{
    bytes[0] = (uint8_t)(value & 0xFF);
    bytes[1] = (uint8_t)(value >> 8 & 0xFF);
}
