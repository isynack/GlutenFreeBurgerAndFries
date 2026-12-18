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
    M->>M: stick x → steering (deadband 448..576, >>4, negated)
    M->>DC: demo_prepare(player, steering)
    DC->>PH: set player vel.x, runway vel.z = scroll
    DC->>PH: despawn coins behind z < -10px
    DC->>PH: if row[0] barrier passed → despawn row, spawn_row()
    M->>M: distance_fp += speed
    M->>PH: tick_physics()
    M->>GP: game_after_physics_with_events(floor_limit = 16px)
    GP->>PH: get_player_hits
    GP->>GP: barrier hit? fell (y ≥ 16px)? else despawn PICKUP hits
    GP->>GL: game_step(pickups, barrier, fell)
    GL-->>GP: GameCue
    GP->>PH: set_scroll_speed(running ? speed : 0)
    GP-->>M: cue
    M->>PL: platform_play_cue(cue)
    Note over M,PL: CUE_DEATH also calls platform_music(false)
```

- Order matters. Physics runs first, and course objects are only recycled in the next tick's `demo_prepare`.
- Barrier overlap is checked before pickups, so death wins over a coin in the same tick.
- Any invalid player ref or failed spawn sets `GAME_ERROR` and the scroll speed to 0.
- Steering: stick x is 0..1023 with a deadband of 448..576. Outside it, `(x - edge) >> 4` is negated and used as the ball's x velocity.
- `DEMO_LEVEL` forces a level-up (`ticks = LEVEL_TICKS - 1`). `DEMO_COIN` and `DEMO_DEATH` inject a pickup or a barrier hit.
