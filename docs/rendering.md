# Rendering

`render_frame()` in `digital/core/src/main.c`, plus `raster.c`, `backdrop.c`, `demo_overlay.c` and `include/renderer.h` (small3dlib).

```mermaid
flowchart TD
    A[render_frame] --> B[hide all models]
    B --> C["place ball + each PICKUP/BARRIER<br/>into a model slot (y negated)"]
    C --> D[S3L_newFrame, raster_begin]
    D --> E[S3L_drawScene]
    E -->|"per visible tri"| F["emit_triangle: shade, 16-bit z"]
    F --> G["raster_add: sort verts, clamp,<br/>edge slopes, depth plane (36B Tri)"]
    G --> H["raster_end(road_row, overlay_row)"]
    H --> I{"for each row y"}
    I --> J["background: backdrop + road"]
    J --> K["draw_span per triangle<br/>(depth line keeps nearest)"]
    K --> L["overlay: HUD, death filter"]
    L --> M[platform_draw_row y, 0..W-1]
```

## Models and camera

- `MODEL_COUNT` = 1 ball + 6 coins + 2 barriers.

| Model | Mesh | Notes |
|---|---|---|
| Ball | icosphere, 20 tris | alternating facet colours so the spin reads |
| Coin | 8-vertex fan, 6 tris | no backface culling, yaw wobbles with `sin(z/8)` |
| Barrier | cube, 12 tris | one shared mesh, separate transforms |

- `place()` copies the physics position into the model transform and **negates y** (physics y is down, S3L y is up).
- The ball spins from `distance_fp` and rolls with its x position.
- Camera is fixed behind the ball: pitch 32, height 16 (`CAMERA_HEIGHT - 3`), back 22.
- `RASTER_MAX_TRIS` = 64. Worst case before culling is 20 + 36 + 24 = 80, and extras are dropped silently (`raster_dropped()` counts them).

## Rasterizer (`raster.c`)

- **No framebuffer.** `raster_end` builds one row at a time (colour line + depth line) and sends it once with `platform_draw_row`, so nothing is drawn twice.
- `raster_add` sorts the vertices top to bottom, clamps to ±1024, and computes the long and short edge slopes (16.16) and the depth plane. Depth is S3L z >> 4 (12 bits).
- `draw_span` fills `[ceil(left), ceil(right))`, so shared edges have no gaps or overdraw. It keeps the nearest pixel using the depth line.
- Row passes:

| Pass | Where | What |
|---|---|---|
| Background | `road_row` | grid backdrop, road, stripes, edge bands, ball shadow |
| Triangles | `draw_span` | ball, coins, barriers |
| Overlay | `overlay_row` | HUD, death filter |

- Diff-send mode (only the changed columns) exists but isn't used here, because both callbacks are set, so every row goes out in full.

## Road and backdrop (`road_row`, `backdrop.c`)

- Solves the floor plane per screen row with the same camera maths as S3L. This gives the road half-width, stripe phase (from `distance_fp`), and the depth `z` used for the ball's shadow.
- The shadow only appears on the row where the floor depth is within 2 px of the ball (`CAMERA_BACK`).
- The floor grid is mirrored about the horizon (`BACKDROP_HORIZON` = 23) to make the ceiling. Horizontal lines are where floor depth crosses a multiple of 16 px, and they thin out when more than one cell passes per row.
- `backdrop_row` is a cheap per-pixel compare and add. The 6 rows nearest the horizon glow brighter, and vertical lines are skipped when cells are under 8 px wide.

## HUD and death screen (`demo_overlay.c`, `overlay_row`)

- HUD is 3×5 bitmap glyphs drawn per row (2×2 px dots). It shows coins (top) and level, with a pause icon when paused.
- When `phase` is `GAME_BARRIER` or `GAME_FALL`:
  - the whole line is converted to inverted greyscale
  - red `GAME OVER` (4×4 px dots) is drawn after the inversion so it stays red
- No ticks run in those phases, but `render_frame` still draws.
