# Course generation

`digital/core/src/demo_course.c`. The file still has "demo" in its name, but it's the real level generator and platform logic.

The ball never moves in z. A staircase of platforms ("pads") scrolls toward it and rises along a gentle hill, so each pad meets the ball at the same height. Each pad ends in a ramp, then a gap, then the next pad.

```mermaid
flowchart LR
    A["pad: flat tiles"] --> B["ramp x3 tiles"] --> C["gap"] --> D["next pad (lower, rolled, offset)"]
```

## Pads

| Field | Meaning |
|---|---|
| `z`, `y`, `x` | front edge, top surface height at the centre line (y down), centre line |
| `roll` / `tan` | random ±8° about z, and its tangent (Q14) |
| `tiles` | length in 12 px tiles (7–9 flat+ramp, ~84–108 px), last 3 are the ramp |
| `ramp_h` | ramp height in px: 12 at level 1, down to 4 at max speed |
| `seed`, `apex_*` | coin layout, arc coin position |

- Pads are plain data. Each tick they advance by exactly what physics moves scrolling objects: `z -= speed`, `y -= rise`.
- Up to 4 pads are alive. A new one is planned when the last pad's end is within 230 px of the ball. A pad is dropped once it is 60 px behind.
- Pad 0 is long and flat, starting 40 px behind the ball, so there's time to get a feel for it.

## The hill

- Drops 1 px per 16 px of distance (`SLOPE_SHIFT` = 4). Pad tops at their centre are on it.
- `rise = speed >> 4` per tick, with the remainder carried so the average is exact (speed goes up in steps of 8).
- Each pad is flat, so a pad rises under the ball while it's on it. Over a pad of length L the ball creeps up L/16 px. That's the sawtooth.

## Ball support

The ball is held on the pad in `demo_prepare()` by writing its velocity before `tick_physics()`:

```mermaid
flowchart TD
    A[pad data advanced] --> B[next ball y = y + vy + gravity]
    B --> C{over a pad? z in length, x within ±15 px}
    C -->|no| F[free: gravity only]
    C -->|yes| D{held last tick, or would end below the surface by ≤ 4 px?}
    D -->|no| F
    D -->|yes| E["vy = target_y - y - gravity<br/>(held, rides roll and ramp exactly)"]
```

- Target = surface at the ball's x (tilted by roll) minus ramp height, minus the sphere's lift.
- "Held" matters. The ball must not keep the velocity that lifted it, or it launches off the start of the ramp. While held, `vy` is set from the surface every tick.
- Leaving the end of the ramp, the ball keeps its last velocity (the ramp's rise rate) and gravity takes over.
- `demo_crashed()`: ball ends a tick more than 4 px below a surface it is over, but inside the slab → it hit the front of a platform → `GAME_BARRIER`.
- The ball can also miss a pad sideways. It falls and `y >= 16 px` ends it (`GAME_FALL`).

## Gaps (the reachability guarantee)

`jump_window()` flies the ball off the ramp with the same integer integrator as the physics (`v += 3; y += v` per tick) and finds the gaps it can cross. It works in the frame that moves with the pads.

| Condition | Why |
|---|---|
| launch velocity = `ramp_h / 36 * speed` | the ramp's rise rate |
| at the tick the next pad's face reaches the ball, ball bottom ≥ next top + 2 px + `u2` | clears the front edge |
| landing (on a surface `u2` lower) is within the flat part, 6 px short of the next ramp | lands on flat, not on the next ramp |
| `u2` = 12 px × (\|tan a\| + \|tan b\|) | worst height difference between the two rolled tops at the same x |

- Gap is picked near the top of the feasible range (biggest gap, shortest landing). Min 8 px.
- Ramp height scales down with speed because jump distance goes with speed² and gravity is fixed. Without it, gaps would be 4–28 px at level 1 and 138–158 px at max speed.
- If nothing works (random roll, short pad): retry with roll 0, then longer pads. `demo_course_fallbacks()` counts the case where all three fail. It's 0 across the tests.
- Lateral: the next pad's centre line moves at most `min(16 px, 27 fp/tick * ticks / 2)` from this one, where `ticks` is the time from takeoff to the next pad. Clamped to ±18 px of the centre.
  - Full stick in `main.c` is 30 fp/tick. 27 leaves margin.
  - Without steering the ball does fall off. `test_course` checks that.

## Coins

- 4 per pad: 3 on the flat part (lateral spread from `seed`), 1 in the air at the apex of the jump, halfway between the two pads. They're physics GHOST pickups (sphere).
- Put out when a pad is within 120 px. At most 6 alive (one per render slot). Missed ones are removed 20 px behind.
- All rise at the same rate as the pads.

## RNG

- xorshift16 (7/9/8). Seeded with `time(NULL)` on SDL and `TMR1` on the PIC, XOR'd in on each restart.
- `demo_course_seed()` makes the next `demo_start` deterministic (tests).

## Cost

- `jump_window` runs once per pad: ~680 inner iterations on average (worst 956), about 2–3 ms on the PIC.
