#ifndef DEMO_COURSE_H
#define DEMO_COURSE_H
#include "game_physics.h"
#include "terrain.h"
/* SDL key-down requests wait for the next 16 ms simulation tick. */
typedef enum { DEMO_COIN = 1, DEMO_DEATH = 2, DEMO_LEVEL = 4, DEMO_RESTART = 8 } DemoAction;
void demo_request(DemoAction action);
const GameState *demo_state(void);
bool demo_start(PlayerRef *player);
bool demo_start_terrain(PlayerRef *player);
bool demo_finish(PlayerRef player);
uint16_t demo_terrain_phase(void);
bool demo_prepare(PlayerRef player, int16_t steering);
/* HUD for raster_end(): draws row y of the overlay into line */
void demo_overlay_row(const GameState *game, uint8_t y, uint16_t *line);
/* Red GAME OVER text for the death screen, drawn after any color filter */
void demo_game_over_row(uint8_t y, uint16_t *line);
#endif
