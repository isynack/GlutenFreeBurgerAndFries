# Architecture

The core is platform-agnostic C under `digital/core`. `main.c` is the glue: it owns the frame loop, runs the physics, and feeds the renderer. SDL and PIC24 each implement `platform.h`.

| Doc | Covers |
|---|---|
| [architecture.md](architecture.md) | whole-repo diagram: platforms, core, tests, tools |
| [frame-loop.md](frame-loop.md) | `core_frame`, fixed-step timing, pause/restart |
| [game-tick.md](game-tick.md) | one 16 ms simulation tick, end to end |
| [game-logic.md](game-logic.md) | phases, coins, cues, level progress |
| [physics.md](physics.md) | world, handles, integration, scrolling |
| [collision.md](collision.md) | closest-point collision checks, and where they fall short |
| [course-generation.md](course-generation.md) | platforms, hill, ramps, gaps, reachability |
| [rendering.md](rendering.md) | S3L → row rasterizer, camera, platforms, HUD, death screen |
| [reachability.md](reachability.md) | how "always reachable" is planned and checked |
| [platform.md](platform.md) | `platform.h` boundary, SDL vs PIC24 |
| [process.md](process.md) | how the hill course was built and checked |
| [tools.md](tools.md) | the programs in `digital/tools/` |

## Layers

```mermaid
flowchart TD
    subgraph Platform["platform/ (sdl or pic24)"]
        P_in[platform_get_input]
        P_draw[platform_draw_row]
        P_snd[platform_play_cue / music]
        P_tick[platform_get_ticks]
    end
    subgraph Core["core/src"]
        MAIN["main.c<br/>core_frame, game_tick, render_frame"]
        DC[demo_course.c<br/>platforms, ramps, coins]
        GP[game_physics.c<br/>hits → game events]
        GL[game_logic.c<br/>phase, coins, cues]
        LP[level_progress.h]
        PH[physics.c]
        COL[collision.c]
        FP[fp_math]
        S3L[renderer.h<br/>small3dlib]
        RAS[raster.c]
        BD[backdrop.c]
        OV[demo_overlay.c]
    end
    Platform -->|core_frame 35Hz| MAIN
    MAIN --> DC --> PH
    MAIN --> GP --> GL --> LP
    GP --> PH
    PH --> COL --> FP
    MAIN --> S3L -->|emit_triangle| RAS
    RAS -->|row callbacks| MAIN
    MAIN --> BD
    MAIN --> OV
    RAS --> P_draw
```

- Platform calls `init_core()` once, then `core_frame()` in a loop. It returns 0 on `BTN_QUIT`.
- `demo_course.c` is the level generator, with "demo" left in the name. `main.c` is the game loop.
- All world coordinates are Q10.6 `int16_t` (`fp6_t`, 64 subunits = 1 px, `PX_TO_FP`). This is because it's a PIC24.
- S3L is configured for the PIC:
  - no z-buffer, sort, or perspective correction
  - `S3L_PIXEL_FUNCTION` is a stub
  - all output goes through `S3L_TRIANGLE_FUNCTION` → `emit_triangle`

## Things worth knowing

- The game is a ball rolling down a hill of platforms. The ball is stationary in z. Platforms scroll toward it, rise 1 px per 16 px, and each has a ramp at its far end in one lane. The next ramp is a lane or two away, so the ball has to cross the platform.
- Platforms are full (three lanes, moving blocks) or third size (one lane, no blocks, sometimes a tunnel). More than half swing in roll, and the ball slides to the low side.
- Steering is scaled with the game's speed (`demo_prepare`), so the ball slides the same distance per px of forward travel at every level.
- Platforms aren't physics objects. The ball is held on them by writing its velocity in `demo_prepare()`. See [collision.md](collision.md#known-limits) for why. Each has a physics anchor, and coins, air coins and blocks are its children, so they follow its position and roll.
- A ramp throws the ball: coming off the top its upward speed is × 8/5, so gaps average 45 px at level 1 and 146 px at max speed. Three bigger air coins hang on the arc, worth two each. The walls of a tunnel kill.
- `game_after_physics_with_events(..., coin, barrier)`: `main.c` passes `DEMO_COIN`/`DEMO_DEATH` through it, so they're debug injection into the real logic path. A crash into a platform, ramp or tunnel mouth comes in the same way. A block comes from the hit list.
- `distance_fp` is a `uint16_t` that wraps. It drives only the ball's spin, not gameplay.
- Triangle budget: 80 per frame (`RASTER_MAX_TRIS`, raised from 64). Measured max is 73 over 24,000 frames. Check `raster_dropped()` if geometry flickers.
- It looks like TRON: dark platforms with cyan edges and a grid, amber chevron ramps, red sliders, white static blocks and magenta spikes that bob out of the floor. The lines are drawn per row from the projected faces, not as triangles. See [rendering.md](rendering.md#the-look).
- The hill is 1 in 8 and the camera rides with the ball's height, late, so landing on the next platform is a drop. The grid scrolls.
- PIC24 build: 90% flash, 86% RAM, about 1.1 KB of stack headroom. RAM is the one to watch: the triangle buffer is 2.9 KB.
- `test_course` plays 18 levels with good, worst-case, no and reckless steering. It's what backs the "always reachable" guarantee.
