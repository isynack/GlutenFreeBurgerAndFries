# Rendering

`render_frame()` in `digital/core/src/main.c`, plus `raster.c`, `backdrop.c`, `demo_overlay.c` and `include/renderer.h` (small3dlib).

```mermaid
flowchart TD
    A[render_frame] --> B[hide all models]
    B --> C["ball from physics; coins (PICKUP) and blocks (BARRIER) from physics"]
    B --> P["demo_course_pads(): slabs, ramp wedges, tunnels"]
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

- Looks along the hill from behind and above the ball: pitch 14 (S3L units, ~10°), focal 150, 26 px above the ball, 56 px behind.
- It follows the ball sideways, 3/5 of the way (`CAMERA_FOLLOW`), so wide platforms and ramp lanes stay in view.
- It rides with the ball's **height**, 3/5 of the way, and late: each frame it closes a quarter of the gap. That hides the creep up a platform (a pad rises under the ball by L/8 px) and keeps the drops. Landing on the next platform, 15–40 px lower, the ball drops through the view and the camera catches up. That is most of what makes it feel like going down a hill.
- A boost opens the field of view (the focal length shrinks by up to 20% over 30 ticks).
- The grid backdrop scrolls: its horizontal lines come toward the camera at the speed of the platforms, so there is always motion. Its vertical lines and horizon stay put.
- The horizon is computed from the pitch (`FOCAL * tan(PITCH)`), row ~38. The track's far end sits below it, which is what makes it read as a descent.
- The ball sits low on the screen. There's lots of room to see what's coming.

## Models

| Model | Count | Mesh | Notes |
|---|---|---|---|
| Ball | 1 | icosphere, 20 tris | alternating facet colours so the spin reads |
| Coin | 5 | diamond, 2 tris | seen from both sides, yaw wobbles with `sin(z/8)`. The nearest 5 get a model. Air coins are drawn a third bigger |
| Slab | 3 | unit cube, 12 tris | stretched by `scale` = half extents (24 or 8 px wide), rotated by roll |
| Wedge | 3 | cube with its near top edge dropped, 6 tris | the ramp, one lane wide, at its lane, same roll as its slab |
| Tunnel | 2 | U-profile, 16 tris, no culling | roof, near ring, outer and inner walls. Visible from both sides |
| Block | 4 | a 7 px cube (12 tris) or a spike (3 tris, both sides) | the model's mesh is switched per block by its kind. See the look below |

- `place()` copies the physics position into the model transform and **negates y** (physics y is down, S3L y is up).
- Roll: physics `angle_t` (65536 = turn) → S3L (512 = turn) with `(roll + 64) >> 7`, same sign. Checked against the physics rotation to within 1 px, including rotating pads (`rollcheck`).
- Slabs, wedges and tunnels come from `demo_course_pads()`. A slab is cut 40 px behind the ball (`CLIP_BEHIND`) so no triangle crosses the near plane. S3L is built with `S3L_NEAR_CROSS_STRATEGY 0`, which drops any triangle that does. The cut is below the bottom of the screen.
- A tunnel is cut 8 px ahead of the ball, so while the ball is in it the mouth stays just ahead and the roof never hides the ball. An earlier version had only the roof and near ring, with culling on, and from the camera most of it was a back face: it showed as a thin band. Drawing both sides fixes that.
- Triangle budget: `RASTER_MAX_TRIS` is **80** (was 64, in `raster.h`: 36 B of RAM per triangle). Extras are dropped silently (`raster_dropped()`). Measured over 24,000 frames (level 35): avg 35, max 73, no drops. Tunnels (16) and blocks (up to 6 visible each) use the most. Coins are diamonds (2 triangles), and a tunnel isn't drawn until it's within 110 px.

## Rasterizer (`raster.c`)

- **No framebuffer.** `raster_end` builds one row at a time (colour line + depth line) and sends it once with `platform_draw_row`, so nothing is drawn twice.
- `raster_add` sorts the vertices top to bottom, clamps to ±1024, and computes the long and short edge slopes (16.16) and the depth plane. Depth is S3L z >> 4 (12 bits).
- `draw_span` fills `[ceil(left), ceil(right))`, so shared edges have no gaps or overdraw. It keeps the nearest pixel using the depth line.
- Row passes:

| Pass | Where | What |
|---|---|---|
| Background | `grid_row` | neon grid floor + mirrored ceiling (`backdrop_row`) |
| Triangles | `draw_span` | ball, coins, slabs, wedges, tunnels, blocks |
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

## The look

Dark surfaces with light lines, after the original TRON. Each kind of thing has its own colour family, so a platform, a ramp and a block can't be mistaken for each other, and none of them is the backdrop's blue.

| Thing | Body | Lines and details |
|---|---|---|
| Platform | near-black navy `(12, 24, 56..)`, near face `(20, 52, 112)`, sides `(8, 18, 46)` | cyan edge lines with light running along them, blue lane lines, a grid a tile (12 px) apart |
| Ramp | dark amber `(48.., 22, 0)`, sides `(78, 34, 0)` | orange chevrons pointing forward and moving toward you, bright yellow edges |
| Slider block | red cube | top `(255, 128, 112)`, near `(255, 36, 60)`, sides `(150, 0, 36)` |
| Static block | white cube | top `(255, 255, 255)`, near `(214, 226, 252)`, sides `(116, 132, 176)` |
| Bobbing block | magenta spike | `(255, 0, 200)` and tints |
| Tunnel | violet | roof `(96, 64, 190)`, ring `(170, 130, 255)` |
| Coin | gold | |
| Ball | blue and white facets | |
| Backdrop | black with a deep blue grid `(14, 26, 104)`, glow `(64, 90, 190)` | |

### How the lines are drawn without triangles

Lines as triangles would need a strip each: a platform's edges, lanes and grid alone would be 20 or more, against a budget of 80 for everything. So:

1. `emit_triangle` records the four projected screen corners (near left, near right, far right, far left) of each platform's top and each ramp's slope, from the two top triangles of the cube and the two slope triangles of the wedge.
2. `overlay_row`, which `raster_end` calls for every row after the triangles, calls `decorate_row`. For each recorded face it finds the row's left and right ends by intersecting the row with the quad's four edges.
3. Along the row, it recolours pixels, but **only pixels that still have the face's own body colour**. So the ball, a block, a coin or another platform that was drawn in front is never drawn over.
4. Each platform slot has its own shade of body colour (blue 56, 64, 72), so a line is never put on a different platform that happens to be in the row.

| Detail | How |
|---|---|
| Edge lines | the first and last 1–2 px of the row. Core colour alternates between white-cyan and cyan by (tile + distance / 256), so the light runs forward |
| Lane lines | at 1/3 and 2/3 of the row's width (full platform), at 1/2 (third-size) |
| Grid | rows where the world z crosses a tile boundary: z is found from the row by perspective, (z of the row) from 1/z being linear down the screen. Not drawn when a cell is under 2 rows tall, or it would fill in |
| Ramp chevrons | per pixel: `(depth × 3 + \|u\| × 3/4 − phase) & 255 < 84`, `u` the position across the slope, so the stripes are V shapes. The phase moves with distance travelled |

- No engine change and no extra triangles. Cost is a few multiplications and one or two divisions per row per face, and a few comparisons per pixel on a ramp.
- The faces are only recorded when both triangles of the top (or slope) were emitted. A platform that is mostly off screen may lose its lines.
