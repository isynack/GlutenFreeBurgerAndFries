# Frame loop

`core_frame()` in `digital/core/src/main.c`.

```mermaid
flowchart TD
    A[elapsed = now - last_ms, cap 200ms] --> B[platform_get_input]
    B --> C{BTN_QUIT?}
    C -->|yes| X[return 0]
    C -->|no| D[edge-detect buttons]
    D --> E{pause edge and phase RUNNING/PAUSED?}
    E -->|yes| F[toggle phase, music pause,<br/>clear accumulator + requests]
    E -->|no| G
    F --> G{phase == RUNNING?}
    G -->|no| H{not PAUSED and<br/>BTN_USE or DEMO_RESTART?}
    H -->|yes| I[start_run + music on]
    H -->|no| K
    I --> K
    G -->|yes| J["acc += elapsed<br/>while acc >= 16ms: game_tick"]
    J --> K[render_frame]
    K --> L[return 1]
```

- Fixed 16 ms sim tick (`LEVEL_TICK_MS`), decoupled from render rate. A frame runs zero or many ticks.
- The 200 ms cap (`MAX_FRAME_TIME`) means at most ~12 catch-up ticks, so there's no spiral of death.
- Button edges are read once per frame, not per tick, so a pause tap can't fall between ticks.
- `DemoAction` requests (`COIN`, `DEATH`, `LEVEL`, `RESTART`) are debug hooks from SDL key-downs. They're OR'd into `requests` and consumed on the next tick.
- Restart (`BTN_USE`) works from `BARRIER`, `FALL` and `ERROR`, not from `PAUSED`. `start_run()` resets distance, game state and the course, then restores scroll speed.
