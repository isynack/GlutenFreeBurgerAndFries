# Process

How the hill course was built: ball rolling down a staircase of rolled platforms with ramps and gaps, from the box-dodging game. Tools are in [tools.md](tools.md).

The rule was to stay inside the existing renderer and physics, and to stop and report if an engine change was required. None was.

```mermaid
flowchart TD
    A[read the core] --> B[probe the engine]
    B --> C[prototype the jump maths]
    C --> D[build the course + renderer]
    D --> E[look at frames]
    E --> F[reachability sweep]
    F -->|bug| G[trace one failing run]
    G --> D
    F -->|pass| H[negative controls]
    H --> I[budgets: triangles, planning, flash, RAM]
    I --> J[tests + docs]
```

## Steps

| # | Step | How | Result |
|---|---|---|---|
| 1 | Baseline | built and ran every test, built the PIC firmware, dumped a frame | 7 suites green. 65% flash, 67% RAM (8 KB part) |
| 2 | Read the engine | physics, collision, raster, S3L config | roll only about z. `RAMP` exists. Triangle cap 64. `S3L_NEAR_CROSS_STRATEGY 0` drops triangles that cross the near plane |
| 3 | Probe the engine | `probe_*`: boxes under a ball, drops, `collision_check` directly, `RAMP` alone | contact tests are unreliable off the box origin. See [collision.md](collision.md#known-limits) |
| 4 | Prototype jumps | `jump.py` with the physics integrator | jump distance goes with speed², so ramp height has to scale with speed |
| 5 | Build | `demo_course.c` (pads, hill, ramps, gaps, coins), `main.c` (camera, models, grid) | first end-to-end frames |
| 6 | Look | `frames` → `sheet.py` → read the PNGs | framing wrong, then fixed. Ramp reads from behind |
| 7 | Check roll | `rollcheck` | sign was flipped (5.7 px off). Fixed, 0.6 px left, from the physics sine table |
| 8 | Sweep | `sweep` with good and worst-edge policies | found two real bugs and a test artifact (below) |
| 9 | Controls | wide gaps, no steering | both die. The test can fail |
| 10 | Budgets | `frames-stats`, `plancost`, xc16 build | triangles over cap, fixed. Planning ~2–3 ms. 71% flash, 72% RAM |
| 11 | Tests and docs | `test_course.c`, edits to two game tests, these docs | 8 of 8 suites |

## What the checks found

| Found by | Problem | Fix |
|---|---|---|
| `probe_rest`, `probe_drop` | a long box lets the ball through. Short tiles still tunnel 11–13% of drops | platforms are not physics objects. The ball is held on an analytic surface |
| `probe_ramp` | `RAMP` loses a sphere on its slope, takes no roll | analytic ramp, follows the roll |
| `rollcheck` | roll sign flipped between physics and S3L | negate once, round the angle |
| `sweep` + `trace` | ball enters the ramp 1 px sunk, gets one big lift velocity and keeps it: launches at 1.4 px/tick instead of 0.4 | "held" state: velocity is set from the surface every tick until the ball leaves it |
| `sweep` | first run died at high speed: test forced speed after `demo_start`, so pad 0 was planned for 64 | run the real level progression, where speed only changes at level boundaries |
| `sweep` control | never-steer survived: platforms only wandered ±12 px on a ±15 px track | wander ±18 px, so steering is needed |
| `frames-stats` | 71 triangles at peak vs cap 64, 3% of frames dropping geometry | coins from 6 to 4 triangles. Now max 59 |
| test | `-PX_TO_FP(1000)` overflowed int16 and flipped the clip plane | use 500 |

## Verification

- Reachability: 80 seeds × 18 levels (about 1.8M ticks) per policy, 0 deaths, 0 fallback pads. `test_course` runs a smaller version (24 seeds).
- Controls: every gap 24 px too wide → all 20 runs die on level 1. Never steering → all die.
- Real path: `frames` runs `core_frame()` with a policy for 24,000 frames (level 35) without dying.
- Budgets: triangles avg 40, max 59 of 64. Planning avg 679 iterations per pad. xc16 build has no warnings.
- Engine: `test_collision`, `test_physics`, `test_raster`, `test_fp_math`, `test_level` pass with no source changes.

## Not verified

- Not run on hardware, and the SDL window wasn't played by hand. Frames were checked through the PPM dump.
- PIC timing is an estimate from iteration counts, not a measurement.
- The platform colours and camera numbers are a first pass. Pitch, focal, slope and platform width are `#define`s in `main.c` and `demo_course.c`.
