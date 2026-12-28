#include "isle/render/sheets.h"

const sheet_info_t sheet_infos[SHEET_COUNT] = {
    {"sprites/map.png", 118, PALETTE_GAME},     {"sprites/units.png", 178, PALETTE_GAME},
    {"sprites/scenes.png", 10, PALETTE_SCREEN}, {"sprites/window.png", 2, PALETTE_GAME},
    {"sprites/dragon.png", 27, PALETTE_GAME},   {"sprites/newgame.png", 6, PALETTE_GAME},
    {"sprites/title.png", 5, PALETTE_SCREEN},   {"sprites/bar.png", 3, PALETTE_GAME},
};

const int island_sizes[ISLAND_COUNT][2] = {
    {50, 50}, {69, 45}, {62, 57}, {78, 57}, {76, 67}, {78, 57}, {74, 45}, {76, 67}, {76, 67}, {37, 27},
};
