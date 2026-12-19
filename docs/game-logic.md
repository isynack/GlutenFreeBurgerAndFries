# Game logic

`game_logic.c`, `game_physics.c`, `level_progress.h`.

```mermaid
stateDiagram-v2
    [*] --> RUNNING: game_reset
    RUNNING --> PAUSED: BTN_PAUSE
    PAUSED --> RUNNING: BTN_PAUSE
    RUNNING --> BARRIER: hit a block, a platform's front, a ramp's side or a tunnel mouth
    RUNNING --> FALL: y ≥ 16px
    RUNNING --> ERROR: bad player ref / spawn fail
    BARRIER --> RUNNING: BTN_USE (start_run)
    FALL --> RUNNING: BTN_USE (start_run)
    ERROR --> RUNNING: BTN_USE (start_run)
```

`GameState` = `LevelProgress`, `coins` (u32), `phase`, `pending_coins`, `quiet_ticks`.

## `game_step(pickups, barrier, fell)`

Returns at most one `GameCue` per tick.

| Thing | Behavior |
|---|---|
| Death | phase → `GAME_BARRIER` (block, or crash into a platform, ramp or tunnel) or `GAME_FALL`, clears pending coins, returns `CUE_DEATH` |
| Coins | `coins` saturates at `UINT32_MAX`. The bigger air coins (collider radius over 3 px) count two: `game_physics` adds 2 for them |
| Coin sfx | `pending_coins` is capped at 8. One `CUE_COIN` plays per 8 quiet ticks (`COIN_TICKS`), so a pickup burst becomes a stream of blips |
| Level up | `level_tick`: every `LEVEL_TICKS` (20000/16 = 1250 ticks), `level++` and `speed += 8` (64 → 192 cap) |
| Level cue | `CUE_LEVEL` sets `quiet_ticks = 25` (`JINGLE_TICKS`), which suppresses coin sfx during the jingle |

## `game_physics.c` (the bridge)

`game_after_physics_with_events(game, player, floor_limit, coin, barrier)`:

1. Not `RUNNING` → return `CUE_NONE`. Missing player → `GAME_ERROR`, scroll 0.
2. `fell = ball.y >= floor_limit` (positive y is down).
3. Walk `physics_get_player_hits`. Any `BARRIER` (a block) → barrier = true. `main.c` also passes `demo_crashed()` in as the `barrier` argument.
4. If neither barrier nor fell, despawn each hit `PICKUP` and count it.
5. `game_step`, then `physics_set_scroll_speed(running ? progress.speed : 0)`.

## Level progress

| Constant | Value |
|---|---|
| `LEVEL_TICK_MS` | 16 |
| `LEVEL_TICKS` | 1250 (20 s) |
| `LEVEL_BASE_SPEED` | 64 (Q10.6 per tick) |
| `LEVEL_SPEED_STEP` | 8 |
| `LEVEL_MAX_SPEED` | 192 |

## Cues

`GameCue` values match the effects-card track numbers. `cue_sound()` in `audio.h` maps cues to onboard `SFX_*` ids.
