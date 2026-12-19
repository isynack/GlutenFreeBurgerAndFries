# Physics

`digital/core/src/physics.c`, `include/physics.h`.

```mermaid
flowchart LR
    subgraph World
        PL["players[1]"]
        OB["objects[32]"]
        SP[speed]
    end
    A[tick_physics] --> B[integrate_velocities]
    B --> B1["player: gravity +3/tick<br/>(cap 640), pos += vel"]
    B --> B2["objects: pos += vel,<br/>then z -= world.speed"]
    B --> B3[parented children follow parent]
    A --> C[check_collisions]
    C --> C1[for each non-INACTIVE object]
    C1 --> C2[collide_objects player, obj]
    C2 -->|hit and obj solid| C3[push player out by delta,<br/>cancel velocity into surface]
    C2 -->|hit| C4[append ObjectRef to player_hits]
```

- Static arrays, no heap. `MAX_PLAYERS` = 1, `MAX_OBJECTS` = 32.
- Axes: x right, y **down**, z forward (into the screen).
- Fixed-point: `fp6_t` Q10.6. `GRAVITY` = 3/tick², `MAX_VELOCITY` = 10 px/tick, `JUMP_VELOCITY` = -6 px/tick (defined, not used by the course).

## Handles

`ObjectRef{index, generation}`. A despawn just sets `INACTIVE`. Spawn reuses the first free slot and bumps the generation (0 is reserved as invalid). Stale refs return NULL from the getters. `PlayerRef` is an alias.

## Object states

| State | Moves | Collides |
|---|---|---|
| `INACTIVE` | no | no |
| `STATIC` | no | yes |
| `ACTIVE` | yes | yes |
| `GHOST` | yes | no (reports hits only) |

## Scrolling

- The ball stays at z=0. Every non-inactive object gets `z -= world.speed` each tick, so the course moves toward the camera.
- The course also rises along a hill: coins are given `vy = -(speed >> 4)`. Blocks are given the velocity that reaches their next position on the pad. Platform data follows the same numbers (see [course-generation.md](course-generation.md)).
- `physics_set_scroll_speed` is driven by `game_physics` (0 when not running).

## Tick

1. `tick_physics_integrate_velocities`: gravity (clamped), optional x drag, `pos += vel`, `roll += omega`. Parented objects skip this and follow the parent's rotated offset afterward. A child whose parent despawned is deactivated.
2. `tick_physics_check_collisions`: clears the hit lists, then for each non-inactive object runs `collide_objects(player, obj, resolve = obj solid)`.
   - On a hit with resolve: `pos += delta`, and the velocity component into the surface is projected out.
   - Every hit is appended to `player_hits[player][]` (refreshed each tick). `game_physics` reads it.
- Only player-vs-object exists. Objects don't collide with each other.

## What the game spawns

| Object | State | Collider | `kind` |
|---|---|---|---|
| Ball | ACTIVE, gravity | sphere r=3 | n/a |
| Coin | GHOST, child of an anchor | sphere r=3 (air coins r=4) | PICKUP |
| Anchor | GHOST, rises and turns with its platform | sphere r=1 | TERRAIN |
| Block | GHOST, child of an anchor, offset changed each tick. Its kind (slide, bob, static) is in `parented.local_roll` | sphere r=3 | BARRIER |

- Platforms and ramps are **not** physics objects. Each platform has a small **anchor** object, and coins, air coins and blocks are **parented** to it (`RigidBody.parented`): the engine moves a child to `anchor + R(roll) * local_offset` each tick, after the anchors have moved, so it follows the platform's position and roll. A parented object ignores its own velocity and the scroll. When the anchor goes the children go. Blocks move by having their offset changed through `physics_get_object_by_ref_mut()`, which `physics.c` has and `physics.h` leaves out. The ball is held on them from `demo_prepare()` by setting its velocity, because the engine's sphere contact test isn't reliable enough for that. See [collision.md](collision.md#known-limits).
- Coins and blocks are GHOSTs. They never push the ball, they only show up in the hit list. Sphere against sphere is exact, so a block hit is reliable, unlike a box.
- The ball rests at y≈0 and creeps up with the pad it's on. Past the edge of a pad it falls, and `y ≥ 16px` triggers `GAME_FALL`.
