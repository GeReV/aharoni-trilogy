/* soldiers.h: a turn of everybody but the peasants. */
#ifndef ISLE_GAME_SOLDIERS_H
#define ISLE_GAME_SOLDIERS_H

#include "isle/game/game.h"

/* Swordsmen, cavalry, elephants, ninjas and spies. SoldierTurn, ISLE 1000:895f */
void turn_soldier(game_t *g, int number, int speed_x, int speed_y);

void turn_monk(game_t *g, int number);
void turn_ram(game_t *g, int number);
void turn_archer(game_t *g, int number);

#endif
