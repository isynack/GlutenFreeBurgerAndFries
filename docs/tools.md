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
| `sweep.c` | C | Reachability sweep: whole runs through every level, per policy. Prints deaths by level, or the last ticks of one failing run |
| `trace.c` | C | Tick-by-tick trace of one run (ball, current and next pad) |
| `plancost.c` | C + `instrument.py` | Counts `jump_window` iterations per planned pad |
| `rollcheck.c` | C | Pushes slab vertices through the real S3L world matrix and compares with the physics rotation |
| `probe_rest.c` | C | Resting ball on a rolled box that slides under it: worst sink by box size, roll, speed |
| `probe_drop.c` | C | Ball dropped onto a rolled box: where it gets through. Rows are roll, columns are ball x |
| `probe_check.c` | C | `collision_check` on one rolled box: which shallow penetrations register |
| `probe_ramp.c` | C | `RAMP` collider alone: detection rate and error along the slope |
| `jump.py` | Python | Prototype of `jump_window` with the physics integrator: feasible gaps by speed and ramp height |
| `instrument.py` | Python | Copies `core/src` and adds counters, leaving the real sources alone |
| `sheet.py` | Python | PPM → 4× PNG, and a 3-column contact sheet |
| `build.sh` | sh | Builds the above |

## Usage

| Command | Output |
|---|---|
| `build/tools/frames out 400 8 24 5` | 400 frames, dumps 24 of them from frame 8, every 5th, as `out_0008.ppm`… |
| `build/tools/frames-stats out 24000` | `triangles/frame avg=40.3 max=59 (cap 64), frames with drops=0` |
| `python3 tools/sheet.py --sheet s.png out_*.ppm` | PNGs plus `s.png` |
| `build/tools/sweep 18 80` | `mode 0: 0/80 runs died, 0 fallback pads` (good), then mode 1 (worst edge) |
| `build/tools/sweep 18 6 1 5` | last ticks of mode 1, seed 5, with the pad positions |
| `build/tools/trace 64 2 25 106` | per-tick ball and pad state at a fixed speed |
| `build/tools/plancost` | `avg/call 679, worst call 956` |
| `build/tools/rollcheck` | `worst mismatch 39.0 fp (= 0.61 px)` |
| `build/tools/probe_drop 8` | tunnelling map for 8 px thick tiles |
| `python3 tools/jump.py` | feasible gap range per speed and ramp height |

## Policies (`sweep.c`, same as `test_course.c`)

| Mode | Behaviour |
|---|---|
| 0 good | sit on the pad's centre line, run for the next pad's once the ramp starts |
| 1 worst edge | sit 10 px off centre on the side away from the next pad until the ramp starts, then run |
| 2 never steer | stick centred |

- All are limited to 27 fp/tick, below what `main.c` gives at full stick (about 30).

## Notes

- `frames` steers with a policy, not a stick, so the PPMs show a competent run.
- `trace` and `sweep` start at base speed. `trace` forces a speed after `demo_start`, which leaves pad 0 planned for 64. Use it to look, not to pass or fail.
- `probe_*` link only `physics.c`, `collision.c` and `fp_math.c`, so they test the engine on its own.
- `rollcheck.c` includes `main.c` directly to reach its static models. It defines its own platform stubs, so don't link it with the SDL platform.
- Pass/fail checks live in `digital/core/tests/test_course.c`. These tools are for finding out why.
