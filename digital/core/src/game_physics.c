#include "game_physics.h"

GameCue game_after_physics(GameState *game, PlayerRef player, fp6_t floor_limit) {
    return game_after_physics_with_events(game, player, floor_limit, false, false);
}

GameCue game_after_physics_with_events(GameState *game, PlayerRef player,
                                       fp6_t floor_limit, bool coin, bool barrier) {
    if (game->phase != GAME_RUNNING)
        return CUE_NONE;
    const PhysicsObject *ball = physics_get_player_by_ref(player);
    if (!ball) {
        game->phase = GAME_ERROR;
        physics_set_scroll_speed(0);
        return CUE_NONE;
    }
    bool fell = ball->body.position.y >= floor_limit;
    uint8_t count = 0, pickups = coin ? 1u : 0u;
    const ObjectRef *hits = physics_get_player_hits(player, &count);
    /* Resolve fatal contacts first, independent of spawn order. */
    for (uint8_t i = 0; i < count; ++i) {
        const PhysicsObject *obj = physics_get_object_by_ref(hits[i]);
        if (obj && obj->object.kind == BARRIER)
            barrier = true;
    }
    if (!barrier && !fell) {
        for (uint8_t i = 0; i < count; ++i) {
            const PhysicsObject *obj = physics_get_object_by_ref(hits[i]);
            if (obj && obj->object.kind == PICKUP && physics_despawn_object(hits[i]))
                pickups = (uint8_t)(pickups + (obj->object.collider.shape.sphere.radius > PX_TO_FP(3) ? 2 : 1)); /* air coins are bigger, and worth two */
        }
    }
    GameCue cue = game_step(game, pickups, barrier, fell);
    physics_set_scroll_speed(game->phase == GAME_RUNNING ? game->progress.speed : 0);
    return cue;
}
