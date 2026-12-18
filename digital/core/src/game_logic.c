#include "../include/game_logic.h"

/* TODO: Tune these durations to the clips on the second DFPlayer. */
#define COIN_TICKS 8u
#define JINGLE_TICKS 25u
#define MAX_PENDING 8u

void game_reset(GameState *game) {
    game->coins = 0;
    game->phase = GAME_RUNNING;
    game->pending_coins = 0;
    game->quiet_ticks = 0;
    level_reset(&game->progress);
}

GameCue game_step(GameState *game, uint8_t pickups, bool barrier, bool fell) {
    if (game->phase != GAME_RUNNING)
        return CUE_NONE;
    if (barrier || fell) {
        game->phase = barrier ? GAME_BARRIER : GAME_FALL;
        game->pending_coins = 0;
        game->quiet_ticks = 0;
        return CUE_DEATH;
    }

    if (UINT32_MAX - game->coins < pickups)
        game->coins = UINT32_MAX;
    else
        game->coins += pickups;

    unsigned pending = (unsigned)game->pending_coins + pickups;
    game->pending_coins =
        (uint8_t)(pending > MAX_PENDING ? MAX_PENDING : pending);
    if (level_tick(&game->progress)) {
        game->quiet_ticks = JINGLE_TICKS;
        return CUE_LEVEL;
    }
    if (game->quiet_ticks)
        --game->quiet_ticks;
    if (!game->quiet_ticks && game->pending_coins) {
        --game->pending_coins;
        game->quiet_ticks = COIN_TICKS;
        return CUE_COIN;
    }
    return CUE_NONE;
}
