/* computer.h: the computer's plan. */
#ifndef ISLE_GAME_COMPUTER_H
#define ISLE_GAME_COMPUTER_H

#include "isle/game/game.h"

/* Once a turn: its extra income, the next attack, and what to build or train. ComputerTurn, ISLE 1000:a1f8 */
void computer_turn(game_t *g);

/* Both players' for their wind mills. PayMillBonus, ISLE 1000:a52c */
void pay_mill_bonus(game_t *g);

#endif
