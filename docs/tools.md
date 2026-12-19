# Tools

`digital/tools/`. Scratch-grade programs used to build and check the hill course. None of them are part of the game, the CMake build or the PIC build. They link the real core sources, so what they measure is what ships.

```bash
cd digital/tools
./build.sh                 # everything into digital/build/tools
./build.sh frames-stats    # the instrumented frame dumper
```

`build.sh` needs `gcc`. `instrument.py` and `sheet.py` need Python 3 (`sheet.py` also needs Pillow). `digital/build/` is git-ignored.

```mermaid
flowchart LR
    subgraph Measure["measure the engine"]
        PR[probe_rest / probe_drop<br/>probe_check / probe_ramp]
    end
    subgraph Design["design"]
        JP[jump.py]
    end
    subgraph Verify["verify the course"]
        SW[sweep] --> TR[trace]
        PC[plancost]
        RC[rollcheck]
    end
    subgraph See["look at it"]
        FR[frames / frames-stats] --> SH[sheet.py]
    end
    PR --> JP --> SW
    IN[instrument.py] -.patches copies for.-> FR
    IN -.-> PC
```

## Programs

| Tool | Kind | What it does |
|---|---|---|
| `frames.c` | C | Runs the real `core_frame()` with a fake platform and a steering policy. Writes chosen frames as PPM |
| `frames-stats` | C + `instrument.py` | Same, built with `TRI_STATS`. Reports triangles per frame, per model, and frames that exceed the raster's 64 |
| `sweep.c` | C | Reachability sweep: whole runs through every level, per policy (good, worst edge, never steer, reckless). Prints deaths by level, or the last ticks of one failing run |
| `trace.c` | C | Tick-by-tick trace of one run (ball, current and next pad) |
| `plancost.c` | C + `instrument.py` | Counts `fly()` iterations (the jump simulation) per planned pad |
| `rollcheck.c` | C | Pushes slab vertices through the real S3L world matrix and compares with the physics rotation |
| `probe_rest.c` | C | Resting ball on a rolled box that slides under it: worst sink by box size, roll, speed |
| `probe_drop.c` | C | Ball dropped onto a rolled box: where it gets through. Rows are roll, columns are ball x |
| `probe_check.c` | C | `collision_check` on one rolled box: which shallow penetrations register |
| `probe_ramp.c` | C | `RAMP` collider alone: detection rate and error along the slope |
| `jump.py` | Python | Prototype of `jump_window` with the physics integrator: feasible gaps by speed and ramp height |
| `instrument.py` | Python | Copies `core/src` and adds counters, leaving the real sources alone |
| `sheet.py` | Python | PPM → 4× PNG, and a 3-column contact sheet |
| `reach.sh` | sh | The whole reachability check in one command (see [reachability.md](reachability.md)) |
| `build.sh` | sh | Builds the above |

## Usage

| Command | Output |
|---|---|
| `build/tools/frames out 400 8 24 5` | 400 frames, dumps 24 of them from frame 8, every 5th, as `out_0008.ppm`… |
| `build/tools/frames out 6000 -2 8 6` | dumps 8 frames (every 6th) taken while the ball is in a tunnel |
| `build/tools/frames-stats out 24000` | `triangles/frame avg=34.6 max=73 (cap 80), frames with drops=0`. The last class in the per-model line is wedges, tunnels and blocks together |
| `python3 tools/sheet.py --sheet s.png out_*.ppm` | PNGs plus `s.png` |
| `tools/reach.sh 18 100` | `test_course`, then the sweep with all four policies, then planning cost. Exit 1 if good or worst-edge dies, or if never-steer or reckless survive |
| `build/tools/sweep 18 80` | `mode 0: 0/80 runs died, 0 fallback pads` (good), then mode 1 (worst edge) |
| `build/tools/sweep 18 100 0 0 3` | all four modes. Never steer and reckless should die in every run |
| `build/tools/sweep 18 6 1 5` | last ticks of mode 1, seed 5, with the pad positions |
| `build/tools/trace 64 2 25 106` | per-tick ball and pad state at a fixed speed |
| `build/tools/plancost` | `avg/call 1684, worst call 3376` |
| `build/tools/rollcheck` | `worst mismatch 59.0 fp (= 0.92 px)` |
| `build/tools/probe_drop 8` | tunnelling map for 8 px thick tiles |
| `python3 tools/jump.py` | feasible gap range per speed and ramp height |

## Policies (`sweep.c`, same as `test_course.c`)

| Mode | Behaviour |
|---|---|
| 0 good | aim for the ramp lane of the platform the ball is over or flying toward |
| 1 worst edge | the same, but sit 4 px off the lane's centre, away from the next lane |
| 2 never steer | stick centred |
| 3 reckless | chase the nearest block |

- A pad's lane is `ramp_base.x` in `CoursePad`. After takeoff the pad is behind the ball, so the target becomes the next pad's lane.
- All ask for the sideways move they want, and the raw steering is `wanted * 32 / speed`, limited to 27. `main.c` scales steering by `speed / 32` and a stick is analog, so a fixed full-stick push would chatter at high speed.
- `test_course` also has a wall-push policy that leans on the tunnel wall while inside one.

## Notes

- `frames` steers with a policy, not a stick, so the PPMs show a competent run.
- `trace` and `sweep` start at base speed. `trace` forces a speed after `demo_start`, which leaves pad 0 planned for 64. Use it to look, not to pass or fail.
- `probe_*` link only `physics.c`, `collision.c` and `fp_math.c`, so they test the engine on its own.
- `rollcheck.c` includes `main.c` directly to reach its static models. It defines its own platform stubs, so don't link it with the SDL platform.
- Pass/fail checks live in `digital/core/tests/test_course.c`. These tools are for finding out why.
