# Rendering

`render_frame()` in `digital/core/src/main.c`, plus `raster.c`, `backdrop.c`, `demo_overlay.c` and `include/renderer.h` (small3dlib).

```mermaid
flowchart TD
    A[render_frame] --> B[hide all models]
    B --> C["ball from physics; coins from physics PICKUPs"]
    B --> P["demo_course_pads(): slabs + ramp wedges"]
    C --> D[S3L_newFrame, raster_begin]
    P --> D
    D --> E[S3L_drawScene]
    E -->|"per visible tri"| F["emit_triangle: shade, 16-bit z"]
    F --> G["raster_add: sort verts, clamp,<br/>edge slopes, depth plane (36B Tri)"]
    G --> H["raster_end(grid_row, overlay_row)"]
    H --> I{"for each row y"}
    I --> J["background: neon grid"]
    J --> K["draw_span per triangle<br/>(depth line keeps nearest)"]
    K --> L["overlay: HUD, death filter"]
    L --> M[platform_draw_row y, 0..W-1]
```

## Camera

- Looks along the hill from behind and above the ball: pitch 14 (S3L units, ~10°), focal 170, 26 px above the ball, 56 px behind.
- The horizon is computed from the pitch (`FOCAL * tan(PITCH)`), row ~35. The track's far end sits below it, which is what makes it read as a descent.
- The ball sits low on the screen. There's lots of room to see what's coming.

## Models

| Model | Count | Mesh | Notes |
|---|---|---|---|
| Ball | 1 | icosphere, 20 tris | alternating facet colours so the spin reads |
| Coin | 6 | hexagon fan, 4 tris | no backface culling, yaw wobbles with `sin(z/8)` |
| Slab | 4 | unit cube, 12 tris | stretched by `scale` = half extents, rotated by roll |
| Wedge | 4 | cube with its near top edge dropped, 6 tris | the ramp. Same roll as its slab |

- `place()` copies the physics position into the model transform and **negates y** (physics y is down, S3L y is up).
- Roll: physics `angle_t` (65536 = turn) → S3L (512 = turn) with `(roll + 64) >> 7`, same sign. Checked against the physics rotation to within 0.6 px.
- Slabs and wedges come from `demo_course_pads()`. A slab is cut 40 px behind the ball (`CLIP_BEHIND`) so no triangle crosses the near plane. S3L is built with `S3L_NEAR_CROSS_STRATEGY 0`, which drops any triangle that does. The cut is below the bottom of the screen.
- Triangle budget: `RASTER_MAX_TRIS` = 64, extras are dropped silently (`raster_dropped()`). Measured over 24,000 frames (level 35): avg 40, max 59, no drops. Coins are the biggest share (avg 15, max 24). That's why they're hexagons.

## Rasterizer (`raster.c`)

- **No framebuffer.** `raster_end` builds one row at a time (colour line + depth line) and sends it once with `platform_draw_row`, so nothing is drawn twice.
- `raster_add` sorts the vertices top to bottom, clamps to ±1024, and computes the long and short edge slopes (16.16) and the depth plane. Depth is S3L z >> 4 (12 bits).
- `draw_span` fills `[ceil(left), ceil(right))`, so shared edges have no gaps or overdraw. It keeps the nearest pixel using the depth line.
- Row passes:

| Pass | Where | What |
|---|---|---|
| Background | `grid_row` | neon grid floor + mirrored ceiling (`backdrop_row`) |
| Triangles | `draw_span` | ball, coins, slabs, wedges |
| Overlay | `overlay_row` | HUD, death filter |

- Diff-send mode (only the changed columns) exists but isn't used here, because both callbacks are set, so every row goes out in full.

## Backdrop (`grid_row`, `backdrop.c`)

- The grid is a floor plane as seen by the scene camera, mirrored about the horizon for the ceiling. It's static. There's no road any more, since platforms are real models.
- Horizontal lines are where floor depth crosses a multiple of 16 px, and they thin out when more than one cell passes per row.
- `backdrop_row` is a cheap per-pixel compare and add. The 6 rows nearest the horizon glow brighter, and vertical lines are skipped when cells are under 8 px wide.

## HUD and death screen (`demo_overlay.c`, `overlay_row`)

- HUD is 3×5 bitmap glyphs drawn per row (2×2 px dots). It shows coins (top) and level, with a pause icon when paused.
- When `phase` is `GAME_BARRIER` or `GAME_FALL`:
  - the whole line is converted to inverted greyscale
  - red `GAME OVER` (4×4 px dots) is drawn after the inversion so it stays red
- No ticks run in those phases, but `render_frame` still draws.
