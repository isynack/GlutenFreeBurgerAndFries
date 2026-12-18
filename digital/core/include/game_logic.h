#ifndef GAME_LOGIC_H
#define GAME_LOGIC_H
#include "level_progress.h"

typedef enum { GAME_RUNNING, GAME_PAUSED, GAME_BARRIER, GAME_FALL, GAME_ERROR } GamePhase;
/* Values also match the effects card tracks. */
typedef enum { CUE_NONE, CUE_COIN, CUE_DEATH, CUE_LEVEL } GameCue;
typedef struct {
    LevelProgress progress;
    uint32_t coins;
    GamePhase phase;
    uint8_t pending_coins;
    uint8_t quiet_ticks;
} GameState;

/* Call once at spawn and on a fresh restart edge. */
void game_reset(GameState *game);
/* Once per 16 ms simulation step. Count only newly removed pickups.
 * Return at most one effects request per tick. */
GameCue game_step(GameState *game, uint8_t pickups, bool barrier, bool fell);
#endif
