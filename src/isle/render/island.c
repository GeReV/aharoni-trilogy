#include "isle/render/island.h"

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
