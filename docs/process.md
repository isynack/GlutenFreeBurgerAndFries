# Process

How the hill course was built, in two rounds. Round 1: a ball rolling down a staircase of rolled platforms with ramps and gaps, from the box-dodging game. Round 2: tunnels, rotating platforms, moving spikes, ramps in a lane, and two platform sizes. Tools are in [tools.md](tools.md).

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

# Round 2: tunnels, rotation, spikes, lanes, sizes

Same rule: no engine changes. The design question came first, because spikes and lanes interact with the reachability guarantee.

```mermaid
flowchart TD
    A[ask what each feature does to the guarantee] --> B[design so it still holds by construction]
    B --> C[build: pads, lanes, spikes, rotation, tunnels, meshes]
    C --> D[sweep: good / worst edge]
    D -->|deaths| E[trace one run, find the cause]
    E --> C
    D -->|0 deaths| F[controls: never steer, reckless]
    F --> G[look at frames, fix the camera]
    G --> H[budgets, xc16 build, tests, docs]
```

## Design decisions

| Feature | Question | Answer |
|---|---|---|
| Ramp in a lane | the ball now has to be in the right lane at the ramp | place the next ramp lane where the ball can be after takeoff (half of 27 fp/tick × flight time). It lands in the lane already |
| Spikes | how can they be dodgeable for sure | only in the lanes the ramp isn't in, swinging ±4 px: a ball in the lane is 7 px clear, contact is 6. Holding the lane is always safe |
| Spikes | collision | physics GHOST `BARRIER` spheres: sphere against sphere is exact, and `game_physics` already ends the run on one |
| Rotation | it changes surface height under the ball | the planner counts ±12° as height uncertainty. The pad stops turning near its ramp. The slide is capped under steering speed |
| Tunnels | a roof over a ball in flight | only on non-rotating third pads, after the landing zone and before the ramp. Walls clamp sideways steering |
| Sizes | full with spikes, third with none | the two sizes only differ in width, spikes, tunnel and rotation |
| Budget | 64 triangles | coins 6 → 4 slots, hexagons, 3-triangle spikes, 8-triangle tunnel with only the visible faces |

## Steps

| # | Step | How | Result |
|---|---|---|---|
| 1 | Header + generator | `CoursePad` gets lane, tunnel and wedge width. `demo_course.c` rewritten | compiles under the repo's strict flags |
| 2 | Models | wedge scaled to a lane, tunnel and spike meshes in `main.c` | first frames with all five features |
| 3 | Sweep | `sweep` with lane-aware policies | 15 of 20 runs died: two causes (below) |
| 4 | Controls | never steer, and a policy that chases the nearest spike | both die in 100 of 100 runs |
| 5 | Look | `frames` → `sheet.py` | platforms ran off the screen edges: camera follows the ball sideways |
| 6 | Budgets | `frames-stats`, `plancost`, xc16 | 58 triangles at peak. Flash 71 → 80%, RAM 72 → 75% |
| 7 | Tests | `test_course` rewritten, `test_game_logic` follower updated | 8 of 8 suites |

## What the checks found

| Found by | Problem | Fix |
|---|---|---|
| `sweep` + `trace` | steering sideways on a tilted ramp changes the surface height under the ball, so launch velocity varied by about ±27% and the ball landed 3 px low | on the wedge the ball's height is the lane's centre line, not the surface at its x |
| `sweep` + `trace` | the held check used the ball's leftover velocity. After a lift onto a ramp the ball looked as if it had left the surface and was released at 1.7 px/tick (the round 1 bug again, in a new place) | judge "held" by position against the surface, not velocity |
| (design) | a rotating ramp lane moves up and down, which also changes the launch | rotation stops 12 px before the ramp, and runs slowly (period 270–540 ticks) |
| xc16 build | `NULL` undeclared on the PIC toolchain, fine on the host | `#include <stddef.h>` |

## Verification

- Reachability: 100 seeds × 18 levels per policy, 0 deaths, 0 fallback pads, for the good policy and for the one that sits 5 px off the lane. `test_course` runs 24 seeds.
- Controls: never steering dies in 100 of 100 runs (65 on level 1). Chasing the spikes dies in 100 of 100 (99 on level 1).
- `test_course` also checks, with counts printed once to rule out vacuous passes: both sizes (57/43%), all three ramp lanes, rotation, tunnels, spikes only on full pads and ≥ 11 px from the ramp lane, spikes moving, and leaning on a tunnel wall for 4,000 ticks without falling.
- Budgets: triangles avg 39, max 58 of 64. Planning avg 681 iterations per pad, worst 2,536. xc16 build has no warnings.
- Engine: the five engine suites pass with no source changes.

## Not verified

- Not run on hardware, and the SDL window wasn't played by hand. Frames were checked through the PPM dump.
- Feel: spike speed, rotation speed and how often each kind of pad turns up are first-pass numbers. `OBST_AMP`, `ROT_AMP`, `DRIFT_K` and the 40% / 35% / 50% odds are `#define`s and literals in `demo_course.c`.
- PIC timing is an estimate. Flash is now at 80%.

# Round 3: feedback from playing it

Feedback: the tunnels weren't visible and couldn't be hit, the ramp was always in the same place so there was no need to move, it played like a flat forward dodge game, platforms should rotate in roll, add some spice, and the triangle limit could go up.

## What was wrong

| Symptom | Cause | Fix |
|---|---|---|
| ramp "always in the same place" | the lane planner put each ramp within a few px of the last, so a ball that never moved always arrived in its lane | next lane 40–100% of what the ball can cover, left or right: 16 px on average. The ball crosses the platform |
| a ball that crosses is on the blocks' ground | blocks patrol the other lanes | blocks start only after the ball has had time to land and get across, and there are fewer when it doesn't fit |
| not enough lateral room, mostly at high speed | steering was a fixed fp/tick, but ticks get shorter as speed goes up | steering scaled by speed / 32: the same sideways distance per px of forward travel at every level |
| tunnel only a thin band | roof and near ring only, with back-face culling on. Most of it was a back face from the camera | 16 triangles, drawn from both sides |
| tunnel not solid | walls clamped steering but the mouth was open | a ball wider than the opening at the mouth is a crash |
| rotation barely noticeable | 12°, 35% of full pads, and it stopped 12 px before the ramp | 16°, 55% of pads of either size, faster, and levels out over the last 60 px so it is flat at takeoff |
| flat feel | one kind of jump | 25% of ramps half as high again, for a long gap. A coin trail from where the ball arrives to the ramp lane |

## Steps

| # | Step | How | Result |
|---|---|---|---|
| 1 | Design | worked out the reach of the ball per px, and where the blocks can start | constants in `demo_course.c` |
| 2 | Generator | lane span, arrival point, block start, rotation fade, long jump, coin trail | compiles under the repo's strict flags |
| 3 | Look | `frames` in a new mode that dumps while the ball is in a tunnel | tunnel plainly visible with the ball under it |
| 4 | Sweep | good and worst-edge policies | good 0 of 40. Worst edge died at tunnel mouths |
| 5 | Trace | the bots' proportional steering | at speed 192 the gain is 6: it chattered ±2.5 px and missed the 5.5 px mouth. The game was fine: the bots now ask for the sideways move they want, as a stick does |
| 6 | Rerun | 100 seeds × 18 levels | 0 deaths, 0 fallbacks for both. Never steer and reckless die in 100 of 100 |
| 7 | Measure | zigzag, triangles, xc16 | ramp shift 16 px average. Triangles peak at 78 of 80 |
| 8 | Trim | tunnels only drawn within 110 px | peak 76 |
| 9 | Tests | `test_course` also checks the shift (≥ 10 px on average) and long jumps | 8 of 8 |

## Verification

- Reachability: 100 seeds × 18 levels per policy, 0 deaths, 0 fallback pads. `test_course` runs 24 seeds.
- Controls: never steering dies in 100 of 100 runs, chasing blocks dies in 100 of 100.
- Triangles avg 42, max 76 of 80, no drops in 24,000 frames (level 35).
- xc16 build has no warnings: flash 84%, RAM 82%.

## Engine change

- `RASTER_MAX_TRIS` in `raster.h`, 64 → 80, as invited. It's the one edit to an engine file. It costs 576 B of RAM. `test_raster` passes unchanged (it uses the macro).
- Going to 96 would take RAM to about 90% and leave little stack.

## Not verified

- Feel again. The numbers to turn: `ROT_AMP`, `ROT_FADE`, `DRIFT_K`, `MEGA_PERCENT` and the 40% / 55% odds in `demo_course.c`, and the `speed / 32` steering scale in `demo_prepare`.
- Not run on hardware. RAM at 82% is close: the PIC's stack has about 1.4 KB.

# Round 4: children, a downhill feel, boost, air coins, deadly tunnel walls

Feedback: coins and blocks should be children of the platform, or they clip through it. It still felt like a flat forward game, not downhill. Write up how reachability is checked and save the scripts. Coins in the air after jumps. A boost off the ramps so gaps can be bigger. More fun. Tunnel walls should kill.

## What was wrong

| Symptom | Cause | Fix |
|---|---|---|
| coins clipped through a rotating pad | coins were placed once at the surface height and then only moved by velocity. A pad that turns moves the surface | each pad has a physics anchor (a GHOST object at its top-surface centre line that rises and turns with it). Coins and blocks are parented to it, so the engine moves them with its position and roll |
| blocks need to slide | a parented object ignores its own velocity | change its local offset each tick through `physics_get_object_by_ref_mut()`, which `physics.c` has and `physics.h` leaves out |
| felt flat, going forward | the hill was 1 in 16 and the camera was fixed, so what moved was a staircase toward you, with the ball creeping up each pad and nothing to show a drop | 1 in 8. The camera rides with the ball's height, late, so landing on the next platform is a drop. The grid scrolls. A boost opens the field of view |
| gaps were small | launch speed was the ramp's own rise rate | the ball leaves the top of a wedge at × 8/5 of it, in the game and in the planner. Gaps went from about 20–70 px to 45–146 px on average (largest 196) |
| nothing to collect in a jump | one apex coin | three bigger coins on the arc, worth two each, parented to the pad it jumps from. That pad is kept until they are behind |
| tunnel walls didn't hurt | they only clamped steering | more than 5.5 px off the centre line, in the mouth or inside, is `GAME_BARRIER`. The mesh is wider so the walls are at the pad's edges |

## Steps

| # | Step | How | Result |
|---|---|---|---|
| 1 | Generator | anchors, children, arcs from `arc_samples()`, boost, slope, air coins, tunnel death | compiles under the repo's strict flags |
| 2 | Renderer | diamond coins, nearest six get a model, camera rides height with a lag, scrolling grid, field of view on boost, wider tunnel | frames show air coins, drops and blocks on tilted pads |
| 3 | Tests | `test_children`: coins and blocks stay the same distance above the surface of tilted pads. `test_tunnel_walls`: leaning on a wall dies | pass |
| 4 | Sweep | 100 seeds × 18 levels | 0 deaths, 0 fallbacks, and controls die |
| 5 | Budgets | `frames-stats`, `plancost`, xc16 | RAM 87%: too much for the stack |
| 6 | Trim | 6 coin models instead of 8, 5 pads instead of 6 | RAM 85%, 1.2 KB of stack left |
| 7 | Write up | `reach.sh`, `reachability.md` | the whole check is one command |

## What the checks found

| Found by | Problem | Fix |
|---|---|---|
| `test_layout` | a block's clearance from the ramp lane was under 11 px. As children they turn with a tilted pad, which shrinks the 16 px lane spacing by cos(roll) and shifts the height offset sideways, about 1.4 px at 16° | swing ±3 px, not ±4. Clearance 7.6 px from a ball in the lane, contact 6 |
| `frames-stats`, xc16 | RAM 87% with 8 coin models and 6 pads | 6 and 5 |
| `plancost` | planning went from 680 to 1,700 iterations per pad: longer flights, gaps to 250 px | accepted, 5–10 ms on the PIC once per pad. Noted |
| `plancost` itself | its own bot was still pushing a raw 27 and died in 80 platforms | it asks for the move it wants like the others |

## Verification

- Reachability: 100 seeds × 18 levels per policy, 0 deaths, 0 fallback pads. Never steering and chasing blocks die in 100 of 100.
- `test_course` also checks, with children following tilted pads, air coins (bigger), and tunnel walls killing.
- Triangles avg 36, max 71 of 80, no drops in 24,000 frames. xc16 build has no warnings: flash 85%, RAM 85%.

## Not verified

- Feel. Whether the camera lag, the 1 in 8 hill and the boost make it read as downhill is a judgement I can't make from still frames: `CAMERA_RISE`, the 1/4 lag, `SLOPE_SHIFT`, `BOOST_NUM/DEN` are the numbers to turn.
- Not run on hardware. RAM at 85% leaves about 1.2 KB for the stack.

# Round 5: block variety and a TRON look

Asked for: blocks that go up and down, blocks that just sit, and a TRON reskin (coloured grids and lines) in which the platforms, ramps and blocks are all different and contrast with the background.

## Decisions

| Question | Answer |
|---|---|
| Where do vertical and static blocks go? | the same lanes as the sliders, the two the ramp isn't in, and after the ball has crossed. A ball holding its lane is exactly as safe as before, so reachability doesn't change |
| How can a bobber be harmless some of the time? | its centre sinks to 4 px below the surface: 7 px from the ball, contact is 6. Up, it stands 9 px out |
| How does `main.c` know a block's kind? | it is in `body.parented.local_roll`. No engine change |
| Lines and grids as triangles? | no: they would cost 20+ per platform against a budget of 80 for the whole scene |
| Lines in the raster? | that would be an engine change, and it needs per-pixel attributes (RAM) |
| So? | `emit_triangle` records each top face's and slope's projected corners. `overlay_row` draws the lines a row at a time, over pixels that still have the face's own colour. Zero triangles, no engine change |

## Steps

| # | Step | How | Result |
|---|---|---|---|
| 1 | Block kinds | `Spike.kind`, `block_local()`, tag in `local_roll`. Found while editing: my splice had duplicated the pad-advance and anchor loops in `demo_prepare`, so pads would have moved twice a tick | repaired, one copy |
| 2 | Theme | palette, face capture, `decorate_row`, spike mesh | first frames in the new look |
| 3 | Look | `frames` → `sheet.py` | backdrop too bright and busy, competing with the platform lines: dimmed |
| 4 | Tests | `test_block_kinds`: all three kinds seen, bobbers go from out to sunk, sliders and static stay on the surface. `test_children` knows the bobber's range | pass |
| 5 | Sweep | 100 seeds × 18 levels | 0 deaths, 0 fallbacks. Controls die |
| 6 | Budgets | xc16 | RAM 90%, stack 764 B. Too tight |
| 7 | Trim | face depth as 16 bit, 3 platform models instead of 4, 5 coin models | RAM 86%, stack 1.1 KB. Flash 90% |

## What the checks found

| Found by | Problem | Fix |
|---|---|---|
| xc16 build | `0x7FFF * 32` overflows a 16-bit int | compute in `S3L_Unit` |
| xc16 build | RAM 90%: the new per-platform face records and a fifth block model | 16-bit depths, fewer models |
| reading the result of my own edit | a splice matched the wrong comment and duplicated the pad-advance and anchor loops in `demo_prepare` | removed the copy before running anything |

## Verification

- Reachability: 100 seeds × 18 levels per policy, 0 deaths, 0 fallbacks. Never steering and chasing blocks die in 100 of 100.
- Triangles avg 35, max 73 of 80, no drops in 24,000 frames. The theme adds none.
- xc16 build has no warnings: flash 90%, RAM 86%.

## Not verified

- It's a look, judged from frames. The colours, the chevron spacing and the speed of the light on the edges are constants at the top of the decoration code in `main.c`.
- Not run on hardware. The per-row line drawing is a few multiplications and one or two divisions per face per row, which I have not timed on the PIC. Flash at 90% is the number to watch.

