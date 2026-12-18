# Row-Based Rasterizer

S3L used to sort triangles back to front and draw each one pixel by pixel
straight to the LCD (the painter's algorithm). Now S3L only projects the
triangles. `core/src/raster.c` builds each screen row in RAM, with a depth line
for visibility, and sends every row to the LCD once.

## Summary

- **No overdraw on the bus**: each row goes out in one LCD window. Before, a
  window opened for every run of pixels, and hidden pixels were sent and then
  painted over.
- **Correct visibility**: a per-row depth test replaces S3L's sort by triangle
  center. That sort got intersecting and overlapping triangles wrong.
- **Each triangle is projected once**: the old sorted path projected every
  triangle twice.
- **No screen clear**: each row's covered columns are remembered for one frame,
  and anything no longer covered is sent as background.
- **One platform drawing call**: `platform_set_pixel()` and
  `platform_clear_screen()` are replaced by `platform_draw_row()`.
- **Background and overlay hooks**: the game passes a row function for the road
  and one for the HUD and death screen. Triangles are drawn between the two.

## Files

| File | Role |
| --- | --- |
| `core/include/raster.h`, `core/src/raster.c` | The rasterizer |
| `core/include/renderer.h` | `S3L_TRIANGLE_FUNCTION` hook in `S3L_drawScene()` |
| `core/include/platform.h` | `platform_draw_row()` API |
| `core/src/main.c` | `emit_triangle()`, `shade()`, `road_row()`, `overlay_row()`, `render_frame()` |
| `core/src/demo_overlay.c` | HUD and GAME OVER text drawn one row at a time |
| `platform/pic24/platform.c` | One LCD window per row, one-time LCD clear at init |
| `platform/sdl/platform.c` | `memcpy` of the row into the emulated LCD memory |
| `core/tests/test_raster.c` | Unit tests with a fake `platform_draw_row()` |
| `core/tests/test_game_frame.c` | Full-game test, decodes RGB565 rows |

## Frame pipeline

```
render_frame()                                   core/src/main.c
  platform_frame_begin()
  raster_begin()                                 forget last frame's triangles
  S3L_drawScene(scene)
    for each visible triangle:
      _S3L_projectTriangle()                     3D -> screen pixels + depth
      S3L_TRIANGLE_FUNCTION = emit_triangle()
        shade()                                  flat RGB565 color
        raster_add()                             setup, store (36 B)
  raster_end(road_row, overlay_row)
    for each row y:
      road_row(y, line)                          background
      draw_span() for each triangle on row y     depth-tested into line
      overlay_row(y, line)                       HUD, death screen
      platform_draw_row(y, x0, x1, line)         one LCD window
  platform_frame_end()
```

## How it was built

Each step was built so it could be checked before the next one started.

1. **Hook into S3L.** S3L gained an `S3L_TRIANGLE_FUNCTION` macro, which falls
   back to `S3L_drawTriangle`. The two `S3L_drawTriangle` calls in the unsorted
   path of `S3L_drawScene()` now go through it. `S3L_SORT` is 0, which removes
   the sort array.
2. **Keep S3L out of `raster.c`.** `renderer.h` is a single-header library with
   non-static definitions, so including it in a second file gives duplicate
   symbols. Instead it forward-declares the hook, as it already did for
   `S3L_PIXEL_FUNCTION`. `main.c` turns S3L types into a plain `RasterTri`, so
   `raster.c` only needs `stdint.h` and `platform.h` and can be tested alone.
3. **Store the triangles.** First `raster_end()` only plotted vertices as dots.
   That checked the coordinates and the drop counter before any real
   rasterizing.
4. **Row loop.** Span filling, the depth test and dirty spans were added, first
   tested against a fake platform in `test_raster.c`.
5. **Platform API.** `platform_draw_row()` was implemented on SDL and the PIC,
   and the old per-pixel API was deleted.
6. **Merge with the game branch.** The game drew its road, sky and HUD with
   `platform_set_pixel()`. Those became per-row callbacks (`road_row()`,
   `demo_overlay_row()`), and `raster_end()` gained the `background` and
   `overlay` parameters. The death screen added later uses the same overlay
   path.

## Implementation details

### Triangle input (`RasterTri`, 20 B)

```c
typedef struct {
    int16_t x[3], y[3]; // screen pixels, may be off screen
    uint16_t z[3];      // S3L depth, larger is farther
    uint16_t color;     // RGB565, flat per triangle
} RasterTri;
```

`emit_triangle()` fills it from S3L's projected vertices:

- After `_S3L_projectTriangle()`, `x` and `y` are already screen pixels.
  `_S3L_mapProjectedVertexToScreen()` stores them as 16-bit `S3L_ScreenCoord`,
  so the `int16_t` cast is safe.
- `z` is view depth, clamped to at least `S3L_NEAR`. `S3L_Unit` is `int32_t`
  even with `S3L_USE_WIDER_TYPES 0`, so `depth_to_u16()` saturates z at
  0xFFFF.
- `shade(model, tri)` picks the color once per triangle, not once per pixel.

### Setup (`raster_add()`, 36 B per stored triangle)

All the division happens here, once per triangle, so the per-row code only
multiplies and adds. 32-bit division is slow on the PIC24.

1. Sort the vertices top to bottom (`a`, `b`, `c`).
2. Clamp x and y to ±1024 (`COORD_MAX`). This only changes triangles with a
   vertex far off screen.
3. Reject triangles with no rows or columns on screen, and zero-area
   triangles. They don't take a slot.
4. Store:
   - `dx02`, `dx01`, `dx12`: edge slopes in 16.16 fixed point, pixels per row
   - `z0` and `dz02`: depth at the top vertex and along the long edge
   - `dzdx`: the depth plane's slope along a row, from twice the triangle's
     signed area (`area2`)

Depth is reduced to 12 bits (`z >> 4`, 32 steps per S3L unit) with 6
fractional bits. This keeps every product inside `int32_t`:

| Value | Worst case |
| --- | --- |
| Edge slope `dx << 16` | 2^11 · 2^16 = 2^27 |
| `dzdx` numerator | 2 · 2^12 · 2^11 · 2^6 = 2^30 |
| `area2` | 2 · 2^11 · 2^11 = 2^23 |
| `dzdx` | clamped to ±4095 · 64, about 2^18, for thin slivers |

The constants are `(int32_t)` casts, not `L` literals. `long` is 64-bit on
Linux and 32-bit on the PIC, and `-Wconversion` rejects the difference.

### Row loop (`raster_end()`)

For each row `y`:

1. Fill the line with the background callback, or with `RASTER_BG_COLOR` if
   only an overlay was given.
2. For each triangle with `y0 <= y < y2`, call `draw_span()`. The depth line
   is reset to `Z_FAR` the first time the row has a triangle.
3. Run the overlay callback.
4. Send the row.

`draw_span()`:

- Finds the row's x on the long edge (0→2) and on the short edge (0→1 above
  the middle vertex, 1→2 below), using multiplies only.
- Covers pixel `x` when `left <= x < right`, with `ceil_px()` rounding. Two
  triangles sharing an edge compute the same edge positions from the same top
  vertex, so every pixel belongs to exactly one of them: no cracks and no
  double pixels.
- Starts the depth on the long edge and steps it by `dzdx` along the row.
  Lower depth wins (`<`).

### Dirty spans (no background or overlay)

`s_prev_x0[y]` and `s_prev_x1[y]` (256 B) hold each row's covered columns from
the last frame as a half-open range `[x0, x1)`. All zeros means empty, so no
init function is needed. Each row:

- sends the union of last frame's and this frame's range;
- sets pixels in the union that nothing covered to `RASTER_BG_COLOR`, which
  erases last frame's pixels;
- skips rows that were empty in both frames.

When a background or overlay is given, either one can change any pixel, so
every row is sent in full and `s_prev` is set to the whole row. A later frame
without them then erases everything.

### Platform (`platform_draw_row(y, x0, x1, line)`)

`line` is the full 160-pixel row indexed by screen x, and only `line[x0..x1]`
is sent. Nothing needs copying, and no offset math is needed.

- **PIC**: `lcd_begin_pixels(x0, y, w, 1)`, `lcd_write_pixels()`,
  `lcd_end_pixels()`, counting windows and pixels for `frame_stats`.
  `init_platform()` fills the LCD once, since its RAM holds noise after
  power-up.
- **SDL**: `memcpy` into the emulated LCD memory.
- **Frame stats**: split at `platform_frame_begin()` (logic) and
  `platform_frame_end()` (draw). The old clear phase is gone.

### Game layers (`core/src/main.c`)

- `road_row()` is the old `draw_road()` loop body for one row. It writes into
  `line[]` instead of calling `platform_set_pixel()`. `render_frame()` sets
  `s_road_ball` before `raster_end()` so the row function can draw the ball's
  shadow.
- `overlay_row()` calls `demo_overlay_row()` for the HUD. On death it inverts
  the row to grayscale and draws `demo_game_over_row()` on top (see
  `DEATH_SCREEN.md`).
- HUD glyphs are 3x5 bitmaps with 2x2-pixel dots. `glyph()` returns early
  unless row `y` falls inside the glyph, then writes the dots for that bitmap
  row.

### Memory (PIC24FJ64GA002, 8 KB RAM)

| Buffer | Size |
| --- | --- |
| `s_tris` (64 × 36 B) | 2304 B |
| `s_line` + `s_depth` | 640 B |
| `s_prev_x0` + `s_prev_x1` | 256 B |

When the merge was fixed, the firmware used 5124 B of data memory (62%),
leaving 3068 B for the stack.

## Testing

`just test test_raster` runs:

- exact coverage of a single triangle;
- a shared edge with no gaps and no double pixels;
- the nearest triangle wins regardless of order;
- intersecting triangles with sloped depth;
- erasing with dirty spans, and skipping empty rows;
- far off-screen vertices;
- background and overlay order;
- the drop counter.

`test_game_frame` runs the whole game against a fake `platform_draw_row()`.
It finds the ball by its RGB565 color (red 3, blue 31).

The real game was also rendered frame by frame through the new path, and the
images were checked by eye. The PIC firmware builds. Frame rate on hardware
has not been measured yet: check `frame_stats` in MPLAB Watches.

## Known limits

- **The road fills every pixel**, so the game sends all 128 full rows every
  frame and dirty spans save nothing. The LCD's full-frame SPI limit (about
  24 fps at 16 bpp, 8 MHz) is the ceiling.
- **Depth is interpolated linearly in screen space** (affine, like
  `S3L_PERSPECTIVE_CORRECTION 0`). Large triangles at a steep angle can show
  small depth errors where they intersect something.
- **Colors are flat per triangle.** Per-pixel shading would need barycentric
  coordinates in the stored triangle.
- **Triangles past `RASTER_MAX_TRIS` (64) are dropped** and counted by
  `raster_dropped()`.
- **Off-screen clamping**: a vertex beyond ±1024 px is moved to the clamp
  range, which slightly changes the slope of its visible edges.
- **`S3L_drawTriangle()` is still compiled but unused**, so `draw_pixel()`
  stays as an empty stub. Removing it would mean editing `renderer.h` further.
