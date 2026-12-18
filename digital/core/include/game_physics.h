#ifndef GAME_PHYSICS_H
#define GAME_PHYSICS_H
#include "game_logic.h"
#include "physics.h"

/* Call after tick_physics, before recycling course objects.
 * Positive Y points down. Supply the Y coordinate below the playable course. */
GameCue game_after_physics(GameState *game, PlayerRef player, fp6_t floor_limit);
GameCue game_after_physics_with_events(GameState *game, PlayerRef player,
                                       fp6_t floor_limit, bool coin, bool barrier);
#endif
