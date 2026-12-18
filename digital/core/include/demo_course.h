#ifndef DEMO_COURSE_H
#define DEMO_COURSE_H
#include "game_physics.h"
/* SDL key-down requests wait for the next 16 ms simulation tick. */
typedef enum { DEMO_COIN = 1, DEMO_DEATH = 2, DEMO_LEVEL = 4, DEMO_RESTART = 8 } DemoAction;
void demo_request(DemoAction action);
const GameState *demo_state(void);
bool demo_start(PlayerRef *player);
bool demo_prepare(PlayerRef player, int16_t steering);
void demo_overlay(const GameState *game);
#endif
