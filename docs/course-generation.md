# Course generation

`digital/core/src/demo_course.c`. The file still has "demo" in its name, but it's the real level generator and platform logic.

The ball never moves in z. A staircase of platforms ("pads") scrolls toward it and rises along a hill, so each pad meets the ball at the same height. Each pad ends in a ramp that throws the ball across a gap to the next pad. The next ramp is a lane or two away, so the ball has to cross the pad to reach it.

```mermaid
flowchart LR
    A["pad: flat tiles<br/>(blocks, tunnel, coins)"] --> B["ramp x3 tiles<br/>in one lane"] -->|boost| C["gap<br/>(air coins)"] --> D["next pad<br/>(lower, other size, lane moved)"]
```

## Pad types

| | Full | Third |
|---|---|---|
| Width | 48 px (half 24), three lanes of 16 | 16 px (half 8), one lane |
| Share | ~60% | ~40% |
| Ramp | one lane: left (-16), middle (0) or right (+16) of the centre line | the whole pad |
| Blocks | 0–2, of three kinds, in the lanes the ramp isn't in, after the ball has crossed to its lane | none |
| Rotation | 55% of pads, ±16° | 55% (not with a tunnel) |
| Tunnel | no | half of them, when the flat part is long enough |
| Static roll | ±8° when not rotating | ±8° |
| Long jump | 25% of pads have a ramp half as high again, so a longer gap | |

- Pad 0 is full, flat, middle lane, no blocks. It starts 40 px behind the ball so there's time to get a feel for it.
- The ramp wedge is one lane wide (16 px) and follows the roll.

## Pads as data

| Field | Meaning |
|---|---|
| `z`, `y`, `x` | front edge, top surface height at the centre line (y down), centre line |
| `roll` / `tan` | current roll about z, and its tangent (Q14) |
| `phase`, `rate` | rotating pads: `roll = 16° * sin(phase) * fade`, `rate` = 0 for a fixed pad |
| `tiles` | length in 12 px tiles (8–11: 5–7 flat + 3 ramp) |
| `ramp_h` | ramp height in px: 12 at level 1, down to 4 at max speed (×1.5 for a long jump) |
| `lane`, `third` | ramp lane (-1, 0, 1), size |
| `tun0`, `tun1` | tunnel over tiles `[tun0, tun1)`, none when equal |
| `enter_x` | where the ball is expected to arrive, for the coin trail and the blocks |
| `nspikes`, `spike0` | how many blocks, and px of flat before the first |
| `gap`, `arc_h[3]`, `arc_to` | the gap after it, and the arc the ball takes across it, for the air coins |
| `anchor` | the physics object the coins and blocks are children of |
| `seed` | coin and block layout |

- Pads are plain data. Each tick they advance by exactly what physics moves scrolling objects: `z -= speed`, `y -= rise`.
- Up to 5 pads are alive. A new one is planned when the last pad's end is within 230 px of the ball. A pad goes once its end, plus the gap after it, is 60 px behind, because its air coins are out there.

## The hill

- Drops 1 px per 8 px of distance (`SLOPE_SHIFT` = 3, about 7°). Pad tops at their centre are on it.
- `rise = speed >> 3` per tick. Speed goes up in steps of 8, so it's exact.
- Each pad is flat, so a pad rises under the ball while it's on it. Over a pad of length L the ball creeps up L/8 px. Each step to the next pad is a drop: `(len_a/2 + gap + len_b/2) / 8`, typically 15–40 px.
- `main.c` hides the creep and keeps the drops: the camera rides with the ball's height, late. See [rendering.md](rendering.md#camera).

## Children and anchors

- Each pad that has a next pad gets an **anchor**: a small GHOST physics object at the pad's top-surface centre line, at its front edge. It rises with the hill (`vy = -rise`) and its roll is set every tick (`omega` = the pad's roll minus its own), so it turns with the pad.
- Coins, air coins and blocks are **parented** to the anchor (`body.parented`). The engine moves a child each tick to `anchor + R(roll) * local_offset`, so they stay the same distance above the surface however the pad tilts or rotates. Before, they were placed by hand and clipped through a rotating pad.
- A child's offset is in the pad's frame: sideways along the surface, up from it, and ahead of the front edge.
- When the anchor is despawned, the engine despawns the children.
- Blocks slide by changing their local x. That uses `physics_get_object_by_ref_mut()`, which `physics.c` has and `physics.h` doesn't declare. A parented object ignores its own velocity, so there's no other way. It's declared in `demo_course.c`.

## Ball support

The ball is held on the pad in `demo_prepare()` by writing its velocity before `tick_physics()`:

```mermaid
flowchart TD
    A[pad data advanced, rotating pads turned, anchors turned] --> B["push = steering × speed / 32<br/>+ slide on a tilted pad"]
    B --> C{over a pad? z in length, x within the pad's half width}
    C -->|no| F[free: gravity only]
    C -->|yes| D{"held last tick: within 4 px of the surface?<br/>not held: would end below it by ≤ 4 px?"}
    D -->|no| F
    D -->|yes| E["vy = target_y - y - gravity<br/>(held, rides roll and ramp exactly)"]
    E --> G{held last tick, now free, and ≥ 73% up a wedge?}
    G -->|yes| H["boost: vy × 8/5"]
```

- Target = surface at the ball's x (tilted by roll), minus the sphere's lift. In a ramp lane in the ramp zone it's the surface at the **lane's centre line** minus the ramp height, so steering across a tilted ramp can't change the launch.
- "Held" is judged by where the ball is against the surface, not by its velocity. The velocity is whatever lifted it there, and judging by it releases the ball into a launch at the start of the ramp.
- **Boost.** Coming off the top of a wedge, the ball's upward speed is the ramp's rise rate × 8/5. That's what makes the gaps bigger: the average at level 1 is 45 px, at max speed 146 px (largest 196). Planning uses the same factor. `demo_course_boost()` counts 30 ticks down after it, and `main.c` opens the field of view with it.
- `demo_crashed()`: ball ends a tick more than 4 px below a surface it is over, but inside the slab. That covers the front of a platform and the **side of a ramp** (entering the lane late). Or it touches a tunnel wall. It ends as `GAME_BARRIER`.
- The ball can also miss a pad sideways, or not be in the ramp's lane, and fall off the end. `y >= 16 px` ends it (`GAME_FALL`).

## Sideways movement

- Steering is scaled with the game's speed: `push = steering * speed / 32`. At base speed that's twice the raw value (up to ~60 fp/tick), at max speed six times. Ticks get shorter as speed goes up, so the ball slides the same **distance per px of forward travel** at every level: at least 27/32 px per px.
- That's what lets the planner talk in distances. A stick is analog, so a player (or a test) asks for the move it wants: `raw = wanted * 32 / speed`.

## Rotation

- 55% of pads swing in roll, ±16°, with a period of 150–330 ticks (`rate` 200–440 of 65536 per tick). The slab and wedge turn with it, and so do the coins and blocks, since they're children.
- It levels out over the 60 px before its ramp (`ROT_FADE`), reaching flat 12 px before it, so it's level at takeoff and rotation can't change the launch. While the ball lands on it, it still swings. The planner counts the roll it has at landing (the amplitude, faded by how far its ramp is).
- A tilted pad the ball is held on slides it toward the low side: `tan(roll) * 64 * speed / 64` fp/tick, about 18 at ±16° at base speed. Steering at 54 beats that. Only while held, so nothing slides in the air. Static pads (±8°) slide a little too.

## Blocks (the obstacles)

- 0–2 per full pad, in the two lanes the ramp isn't in. Three kinds, picked per block (40 / 35 / 25%):

| Kind | Does | Looks like |
|---|---|---|
| `BLOCK_SLIDE` | swings ±3 px across its lane, period 80–160 ticks, either direction | red cube |
| `BLOCK_BOB` | stays in its lane and rises out of the surface and sinks back into it: its centre goes from 6 px above (standing 9 px out) to 4 px below the surface. Sunk, it is 7 px from the ball, so harmless | magenta spike, as much of it as is out |
| `BLOCK_STATIC` | just sits | white cube |

- The kind is tagged in the block's `body.parented.local_roll` (nothing else uses it for a sphere, and it stays put because the child's `omega` is 0), where `main.c` reads it to pick a mesh and colour. A bobber's height is its local offset, which `main.c` also reads.
- Physics GHOST objects of kind `BARRIER`, sphere r=3, children of the pad's anchor. The sphere test is reliable, and `game_physics` already ends the run on a `BARRIER` hit. Up to 4 alive.
- They start after the ball has had time to land and cross to the ramp lane: `spike0 = landing + (lateral distance to cover ÷ 27/32 × 1.4) + 8 px`, and a second one 14 px later if it fits before the last 14 px of flat. If it doesn't fit there are fewer.
- A ball in the ramp lane (centre ±4 px) is at least 7.6 px from the nearest block, even allowing for the tilt shrinking the lane spacing. Contact is 6. So holding the lane is always safe. Leaving it for the coins in the other lanes is the risk.

## Tunnels

- On non-rotating third-size pads. Starts after the ball's landing zone, so a ball in flight never passes through the roof, and ends where the flat part ends, before the ramp.
- **The walls kill.** Inside, or at the mouth, a ball more than 5.5 px off the centre line (the pad's half width less the ball's radius, plus half a px) hits a wall: `GAME_BARRIER`. The tunnel's inner walls are at the pad's edges, and the mesh is drawn wider to fit around them.
- Drawn as a roof on two walls, from both sides (16 triangles, culling off). It's cut 8 px ahead of the ball, so it always looks like the mouth is just ahead, and only drawn once it's within 110 px.

## Gaps (the reachability guarantee)

`jump_window()` flies the ball off the ramp with the same integer integrator as the physics (`v += 3; y += v` per tick) via `fly()`, and finds the gaps it can cross. It works in the frame that moves with the pads. [reachability.md](reachability.md) says how this is checked.

| Condition | Why |
|---|---|
| launch velocity = `ramp_h / 36 * speed * 8/5` | the ramp's rise rate, boosted |
| at the tick the next pad's face reaches the ball, ball bottom ≥ next top + 2 px + `u2` | clears the front edge |
| landing (on a surface `u2` lower) is within the flat part, 6 px short of the next ramp | lands on flat, not on the next ramp |
| `u2` = (half_w_a - 3) × \|tan a at takeoff\| + (half_w_b - 3) × max\|tan b\| | worst height difference between the two tops at the same x. A rotating pad is level at takeoff, and counts its faded amplitude at landing |

- Gap is picked near the top of the feasible range (biggest gap, shortest landing). Min 8 px, max 250.
- Ramp height scales down with speed because jump distance goes with speed² and gravity is fixed.
- If nothing works: retry with no rotation and no roll, then longer pads. `demo_course_fallbacks()` counts the case where all three fail. It's 0 across the tests.

## Lanes (where the next ramp goes)

- The next ramp lane is put a long way from this one, so the ball has to cross: `span` is a flight's worth of sideways movement plus, for a full pad, the rest of its flat part, at 60% of `reach`. The shift is 40–100% of `span`, left or right, capped at 26 px. Measured: 16 px on average, 92% at 10 px or more. A lane is 16 px.
- A third-size pad is one lane, so the ball has to be on it by the time its front arrives: the shift is limited to what the flight covers.
- A full pad is wide enough to land on off-lane, and the ball crosses to the lane along the flat part. The pad's centre is `lane - side × 16`, within ±28 px of the centre line. The planner checks that the ball's path (a straight line from this lane at full speed, capped at the flight's reach) is on the new pad when its front arrives.
- Without steering the ball does fall, and the blocks do kill. `test_course` checks both.

## Coins

- 6 per pad. 3 on the flat part, on the line from where the ball arrives to the ramp lane (the first and last pushed toward a side lane, as the risky ones). 3 **in the air** past the far end, on the arc the ball takes across the gap (at 1/4, 2/4 and 3/4 of the way, from `arc_samples()`, which flies the same boosted jump). The air coins are bigger (radius 4) and worth two.
- They're physics GHOST pickups (sphere), children of the pad's anchor. Put out when a pad is within 120 px and has a next pad. At most 6 alive (one per render slot). Missed ones are removed 20 px behind.

## RNG

- xorshift16 (7/9/8). Seeded with `time(NULL)` on SDL and `TMR1` on the PIC, XOR'd in on each restart.
- `demo_course_seed()` makes the next `demo_start` deterministic (tests).

## Cost

- `jump_window` runs once per pad: ~1,700 `fly` iterations on average (worst 3,400), roughly 5–10 ms on the PIC. The boost lengthens flights, and gaps go up to 250 px.
- Flash 85%, RAM 85% on the 24FJ64GA002, with about 1.2 KB of stack headroom.
