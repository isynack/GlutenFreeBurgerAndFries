#ifndef DEMO_COURSE_H
#define DEMO_COURSE_H
#include "game_physics.h"
bool demo_start(PlayerRef *player);
bool demo_prepare(PlayerRef player, int16_t steering);
void demo_overlay(const GameState *game, PlayerRef player);
#endif
