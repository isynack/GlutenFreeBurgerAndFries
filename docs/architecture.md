# Software architecture

Whole-repo view: platforms, the platform-agnostic core, and the verification code that links it. For the core in more detail see the layer diagram in [README.md](README.md#layers).

![architecture](architecture.png)

<details><summary>Mermaid source</summary>

```mermaid
flowchart TB
    subgraph PLATFORMS["Platforms: each implements platform.h and calls core_frame() in a loop"]
        direction LR
        SDL["<b>platform/sdl</b> (PC emulator)<br/>main.c, platform.c<br/>SDL3: keyboard/gamepad,<br/>texture, audio callback"]
        PIC["<b>platform/pic24</b> (hardware)<br/>main.c, platform.c, lib/<br/>ADC joystick + buttons, LCD,<br/>Timer3 speaker, DFPlayer, iLED"]
    end

    PLAT{{"<b>core/include/platform.h</b><br/>get_input, get_ticks, draw_row,<br/>play_cue, music, frame_begin/end"}}

    subgraph CORE["core/src: platform-agnostic C, Q10.6 fixed point"]
        direction TB
        MAIN["<b>main.c</b><br/>core_frame: fixed 16 ms tick,<br/>pause / restart, render_frame"]

        subgraph SIM["Simulation"]
            direction TB
            DC["demo_course.c<br/>level generator"]
            GP["game_physics.c<br/>hits to game events"]
            GL["game_logic.c<br/>phase, coins, cues"]
            PH["physics.c"]
            COL["collision.c"]
            FP["fp_math.c"]
        end

        subgraph GFX["Rendering"]
            direction TB
            REN["renderer.h<br/>small3dlib (S3L)"]
            RAS["raster.c<br/>triangles to row spans"]
            BD["backdrop.c"]
            OV["demo_overlay.c<br/>HUD, death screen"]
        end

        AUD["audio.c<br/>3 square-wave channels"]
    end

    subgraph DEV["Verification, built separately"]
        direction LR
        TESTS["core/tests<br/>unit + course tests"]
        TOOLS["tools/<br/>sweep, frames, trace, probes,<br/>instrument.py"]
    end

    SDL -->|"implements"| PLAT
    PIC -->|"implements"| PLAT
    SDL -->|"core_frame()"| MAIN
    PIC -->|"core_frame()"| MAIN
    SDL -->|"mix samples"| AUD
    PIC -->|"mix samples"| AUD

    MAIN -->|"input, time, cues"| PLAT
    RAS -->|"draw_row"| PLAT

    MAIN --> DC
    MAIN --> GP
    DC --> PH
    GP --> PH
    GP --> GL
    PH --> COL --> FP

    MAIN --> BD
    MAIN --> OV
    MAIN --> REN
    REN -->|"emit_triangle"| RAS
    RAS -.->|"row callbacks"| MAIN

    TESTS -->|"link"| MAIN
    TOOLS -->|"link real core"| MAIN
```

</details>

Re-render after editing `architecture.mmd`:

```bash
npx @mermaid-js/mermaid-cli -i architecture.mmd -o architecture.png -s 2 -b white
```

When changing the diagram, update the fenced copy above too.
