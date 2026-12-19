# Simulation tick

`game_tick()` in `digital/core/src/main.c`. Runs once per 16 ms, only while `phase == GAME_RUNNING`.

```mermaid
sequenceDiagram
    participant M as main.c game_tick
    participant DC as demo_course
    participant PH as physics
    participant GP as game_physics
    participant GL as game_logic
    participant PL as platform
    M->>M: stick x → steering (deadzone ±16 around 512, >>4, negated)
    M->>DC: demo_prepare(player, steering)
    DC->>DC: plan / retire pads, put out coins and blocks
    DC->>PH: coin velocity = rise; retire missed coins
    DC->>DC: advance pad data (z -= speed, y -= rise), turn rotating pads
    DC->>PH: anchors: rise and turn with their pad. blocks: offset changed, they follow the anchor
    DC->>PH: ball velocity: x = steering × speed / 32 + slide + tunnel walls, z restored, y held to pad/ramp surface
    Note over DC,PH: coming off the top of a wedge, vy × 8/5 (the boost)
    M->>M: distance_fp += speed
    M->>PH: tick_physics()
    M->>GP: game_after_physics_with_events(floor_limit = 16px, coin, barrier = DEBUG or demo_crashed)
    GP->>PH: get_player_hits
    GP->>GP: barrier hit? fell (y ≥ 16px)? else despawn PICKUP hits
    GP->>GL: game_step(pickups, barrier, fell)
    GL-->>GP: GameCue
    GP->>PH: set_scroll_speed(running ? speed : 0)
    GP-->>M: cue
    M->>PL: platform_play_cue(cue)
    Note over M,PL: CUE_DEATH also calls platform_music(false)
```

- Order matters. Pad data and the ball's velocity are set before physics so the ball ends the tick on the surface. See [course-generation.md](course-generation.md).
- Physics only integrates the ball (gravity + the velocity set above) and moves coins and blocks. It doesn't collide the ball with platforms, only with coins and blocks.
- Death by a block is a `BARRIER` hit from physics. Death by crash (`demo_crashed`) is passed in as the `barrier` flag, so it ends as `GAME_BARRIER`. Death by falling is `y >= 16 px`.
- Barrier overlap is checked before pickups, so death wins over a coin in the same tick.
- Any invalid player ref or failed spawn sets `GAME_ERROR` and the scroll speed to 0.
- Steering: stick x is 0..1023 with a deadzone of 496..528. Outside it, `(x - edge) >> 4` is negated and used as the ball's x velocity (about ±30 raw at full stick; `demo_prepare` scales it by speed / 32).
- `DEMO_LEVEL` forces a level-up (`ticks = LEVEL_TICKS - 1`). `DEMO_COIN` and `DEMO_DEATH` inject a pickup or a barrier hit.
