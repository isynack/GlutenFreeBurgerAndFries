# Course generation

`digital/core/src/demo_course.c`. The file still has "demo" in its name, but it's the real level generator and platform logic.

The ball never moves in z. A staircase of platforms ("pads") scrolls toward it and rises along a gentle hill, so each pad meets the ball at the same height. Each pad ends in a ramp, then a gap, then the next pad.

```mermaid
flowchart LR
    A["pad: flat tiles<br/>(spikes, tunnel)"] --> B["ramp x3 tiles<br/>in one lane"] --> C["gap"] --> D["next pad<br/>(lower, other size, lane moved)"]
```

## Pad types

| | Full | Third |
|---|---|---|
| Width | 48 px (half 24), three lanes of 16 | 16 px (half 8), one lane |
| Share | ~60% | ~40% |
| Ramp | one lane: left (-16), middle (0) or right (+16) of the centre line | the whole pad |
| Blocks | 0–2, moving, in the lanes the ramp isn't in, after the ball has crossed to its lane | none |
| Rotation | 55% of pads, ±16° | 55% (not with a tunnel) |
| Tunnel | no | half of them, when the flat part is long enough |
| Static roll | ±8° when not rotating | ±8° |
| Long jump | 25% of pads have a ramp half as high again, so a longer gap | |

- Pad 0 is full, flat, middle lane, no spikes. It starts 40 px behind the ball so there's time to get a feel for it.
- The ramp wedge is one lane wide (16 px) and follows the roll.

## Pads as data

| Field | Meaning |
|---|---|
| `z`, `y`, `x` | front edge, top surface height at the centre line (y down), centre line |
| `roll` / `tan` | current roll about z, and its tangent (Q14) |
| `phase`, `rate` | rotating pads: `roll = 16° * sin(phase) * fade`, `rate` = 0 for a fixed pad |
| `tiles` | length in 12 px tiles (8–11: 5–7 flat + 3 ramp) |
| `ramp_h` | ramp height in px: 12 at level 1, down to 4 at max speed |
| `lane`, `third` | ramp lane (-1, 0, 1), size |
| `tun0`, `tun1` | tunnel over tiles `[tun0, tun1)`, none when equal |
| `enter_x` | where the ball is expected to arrive, for the coin trail and the blocks |
| `nspikes`, `spike0` | how many blocks, and px of flat before the first |
| `seed`, `apex_*` | coin and block layout, arc coin position |

- Pads are plain data. Each tick they advance by exactly what physics moves scrolling objects: `z -= speed`, `y -= rise`.
- Up to 4 pads are alive. A new one is planned when the last pad's end is within 230 px of the ball. A pad is dropped once it is 60 px behind.

## The hill

- Drops 1 px per 16 px of distance (`SLOPE_SHIFT` = 4). Pad tops at their centre are on it.
- `rise = speed >> 4` per tick, with the remainder carried so the average is exact (speed goes up in steps of 8).
- Each pad is flat, so a pad rises under the ball while it's on it. Over a pad of length L the ball creeps up L/16 px. That's the sawtooth.

## Ball support

The ball is held on the pad in `demo_prepare()` by writing its velocity before `tick_physics()`:

```mermaid
flowchart TD
    A[pad data advanced, rotating pads turned] --> B["push = steering × speed / 32<br/>+ slide on a tilted pad<br/>clamped by tunnel walls"]
    B --> C{over a pad? z in length, x within the pad's half width}
    C -->|no| F[free: gravity only]
    C -->|yes| D{"held last tick: within 4 px of the surface?<br/>not held: would end below it by ≤ 4 px?"}
    D -->|no| F
    D -->|yes| E["vy = target_y - y - gravity<br/>(held, rides roll and ramp exactly)"]
```

- Target = surface at the ball's x (tilted by roll), minus the sphere's lift. In a ramp lane in the ramp zone it's the surface at the **lane's centre line** minus the ramp height, so steering across a tilted ramp can't change the launch.
- "Held" is judged by where the ball is against the surface, not by its velocity. The velocity is whatever lifted it there, and judging by it releases the ball into a launch at the start of the ramp.
- Leaving the end of the ramp, the ball keeps its last velocity (the ramp's rise rate) and gravity takes over.
- `demo_crashed()`: ball ends a tick more than 4 px below a surface it is over, but inside the slab. That covers the front of a platform and the **side of a ramp** (entering the lane late). It ends as `GAME_BARRIER`.
- The ball can also miss a pad sideways, or not be in the ramp's lane, and fall off the end. `y >= 16 px` ends it (`GAME_FALL`).

## Sideways movement

- Steering is scaled with the game's speed: `push = steering * speed / 32`. At base speed that's twice the raw value (up to ~60 fp/tick), at max speed six times. Ticks get shorter as speed goes up, so the ball slides the same **distance per px of forward travel** at every level: at least 27/32 px per px.
- That's what lets the planner talk in distances. A stick is analog, so a player (or a test) asks for the move it wants: `raw = wanted * 32 / speed`.

## Rotation

- 55% of pads swing in roll, ±16°, with a period of 150–330 ticks (`rate` 200–440 of 65536 per tick). The slab and wedge turn with it.
- It levels out over the 60 px before its ramp (`ROT_FADE`), reaching flat 12 px before it, so it's level at takeoff and rotation can't change the launch. While the ball lands on it, it still swings. The planner counts the roll it has at landing (the amplitude, faded by how far its ramp is).
- A tilted pad the ball is held on slides it toward the low side: `tan(roll) * 64 * speed / 64` fp/tick, about 18 at ±16° at base speed. Steering at 54 beats that. Only while held, so nothing slides in the air. Static pads (±8°) slide a little too.

## Blocks (the moving obstacles)

- 0–2 per full pad, in the two lanes the ramp isn't in. Each swings ±4 px about its lane centre, period 80–160 ticks, in a random direction.
- Physics GHOST objects of kind `BARRIER`, sphere r=3, drawn as red cubes. The sphere test is reliable, and `game_physics` already ends the run on a `BARRIER` hit. Up to 3 alive.
- They start after the ball has had time to land and cross to the ramp lane: `spike0 = landing + (lateral distance to cover ÷ 27/32 × 1.4) + 8 px`, and a second one 14 px later if it fits before the last 14 px of flat. If it doesn't fit there are fewer.
- Each tick `demo_prepare` sets a block's velocity to reach its next position, which includes the surface height under it, so it follows a rolled or rotating pad.
- A ball in the ramp lane (centre ±5 px) is at least 7 px from the nearest block. Contact is 6. So holding the lane is always safe. Leaving it for the coins in the other lanes is the risk.

## Tunnels

- On non-rotating third-size pads. Starts after the ball's landing zone, so a ball in flight never passes through the roof, and ends where the flat part ends, before the ramp.
- Inside, the walls hold the ball: its sideways move is clamped to the pad's half width less the ball's radius.
- The mouth is a wall: a ball more than 5.5 px off the centre line when the mouth reaches it is a crash (`GAME_BARRIER`).
- Drawn as a roof on two walls, from both sides (16 triangles, culling off). It's cut 8 px ahead of the ball, so it always looks like the mouth is just ahead, and only drawn once it's within 110 px.

## Gaps (the reachability guarantee)

`jump_window()` flies the ball off the ramp with the same integer integrator as the physics (`v += 3; y += v` per tick) via `fly()`, and finds the gaps it can cross. It works in the frame that moves with the pads.

| Condition | Why |
|---|---|
| launch velocity = `ramp_h / 36 * speed` | the ramp's rise rate |
| at the tick the next pad's face reaches the ball, ball bottom ≥ next top + 2 px + `u2` | clears the front edge |
| landing (on a surface `u2` lower) is within the flat part, 6 px short of the next ramp | lands on flat, not on the next ramp |
| `u2` = (half_w_a - 3) × max\|tan a\| + (half_w_b - 3) × max\|tan b\| | worst height difference between the two tops at the same x. A rotating pad counts as ±12° |

- Gap is picked near the top of the feasible range (biggest gap, shortest landing). Min 8 px.
- Ramp height scales down with speed because jump distance goes with speed² and gravity is fixed.
- If nothing works: retry with no rotation and no roll, then longer pads. `demo_course_fallbacks()` counts the case where all three fail. It's 0 across the tests.

## Lanes (where the next ramp goes)

- The next ramp lane is put a long way from this one, so the ball has to cross: `span` is a flight's worth of sideways movement plus, for a full pad, the rest of its flat part, at 60% of `reach`. The shift is 40–100% of `span`, left or right, capped at 26 px. Measured: 16 px on average, 92% at 10 px or more. A lane is 16 px.
- A third-size pad is one lane, so the ball has to be on it by the time its front arrives: the shift is limited to what the flight covers.
- A full pad is wide enough to land on off-lane, and the ball crosses to the lane along the flat part. The pad's centre is `lane - side × 16`, within ±28 px of the centre line. The planner checks that the ball's path (a straight line from this lane at full speed, capped at the flight's reach) is on the new pad when its front arrives.
- Without steering the ball does fall, and the blocks do kill. `test_course` checks both.

## Coins

- 4 per pad: 3 on the flat part, on the line from where the ball arrives to the ramp lane (the first and last pushed toward a side lane, as the risky ones), 1 in the air at the apex of the jump, halfway between the two lanes. They're physics GHOST pickups (sphere).
- Put out when a pad is within 120 px. At most 4 alive (one per render slot). Missed ones are removed 20 px behind. All rise at the same rate as the pads.

## RNG

- xorshift16 (7/9/8). Seeded with `time(NULL)` on SDL and `TMR1` on the PIC, XOR'd in on each restart.
- `demo_course_seed()` makes the next `demo_start` deterministic (tests).

## Cost

- `jump_window` runs once per pad: ~680 `fly` iterations on average (worst 2,536), a few ms on the PIC.
- Flash 84%, RAM 82% on the 24FJ64GA002 with all of this and the larger triangle buffer.
