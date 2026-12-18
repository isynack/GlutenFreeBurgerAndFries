# Death Screen

When the player dies (`GAME_BARRIER` or `GAME_FALL`), the frame turns into an
inverted black-and-white negative and a large red "GAME OVER" is drawn on top.

## Summary

- **Black-and-white negative**: every pixel is converted to grayscale and
  inverted, HUD included.
- **"GAME OVER" text**: 4x4-pixel dots, letters 12x20 px, centered on screen.
- **Red text**: drawn after the inversion so it keeps its color.
- **Old X marker removed**: it was drawn whenever the game wasn't running.
  `GAME_ERROR` now shows no indicator.

## Files changed

| File | Change |
| --- | --- |
| `core/src/main.c` | `overlay_row()` applies the inversion and calls the text function |
| `core/src/demo_overlay.c` | Removed the X marker; added `demo_game_over_row()` |
| `core/include/demo_course.h` | Declared `demo_game_over_row()` |

## Implementation details

### Frame pipeline

`raster_end(road_row, overlay_row)` (`core/src/raster.c`) builds each screen
row in this order:

1. `road_row()` fills the row with the road and background.
2. Model triangles are rasterized over it.
3. `overlay_row()` runs last, then the row is sent to the display.

Because the overlay sees the finished row, one pass over `line[]` can filter
the whole frame. No per-model or per-object changes are needed.

### Inversion (`overlay_row()` in `core/src/main.c`)

After `demo_overlay_row()` draws the HUD, if `game.phase` is `GAME_BARRIER` or
`GAME_FALL`, each RGB565 pixel is unpacked and converted:

```c
r = (c >> 8) & 0xF8;  g = (c >> 3) & 0xFC;  b = (c << 3) & 0xF8;
inv = 255 - ((r + 2*g + b) >> 2);   // inverted luminance
line[x] = rgb(inv, inv, inv);
```

The luminance is a cheap weighted average (`(r + 2g + b) / 4`). It needs no
multiplies, which suits the PIC24. Dark areas become light and light areas
become dark.

### Text (`demo_game_over_row()` in `core/src/demo_overlay.c`)

- Each letter is a 3x5 bitmap packed into 15 bits, one octal digit per row,
  top row first. For example `G` is `074557` (rows 7, 4, 5, 5, 7).
- The string is `{G, A, M, E, space, O, V, E, R}`, stored as an array of
  bitmaps. A space is `0`.
- Constants: `DOT = 4`, `TOP = 54`, `LEFT = 10`, `PITCH = 16`. Nine slots at
  16 px is 144 px, minus the 4 px trailing gap, so the text is 140 px wide on
  the 160 px screen.
- For each screen row `y`, the function returns early outside
  `TOP .. TOP + 5 * DOT`. Otherwise it works out the bitmap row
  `(y - TOP) / DOT` and writes `DOT` pixels per set bit.

### Color order

`demo_game_over_row()` is called from `overlay_row()` after the inversion
loop, so the red isn't turned gray. The color is
`rgb888_to_rgb_565(0, 0, 255)`, which looks red because the display shows the
red and blue channels swapped. If the panel really is BGR, the rest of the
game's colors are swapped too. That is best fixed once in the platform
driver, after which the text can go back to `(255, 0, 0)`.

### Lifecycle

There is no new state. The effect depends only on `game.phase`, which
`game_step()` sets on death (`core/src/game_logic.c`). Restart (`BTN_USE`)
calls `start_run()` and `game_reset()`, which sets the phase back to
`GAME_RUNNING`, so the effect clears by itself.

## Testing

Builds cleanly, and `test_game_frame`, `test_game_logic` and `test_raster`
pass. I haven't checked the result on screen. Press `K` in the SDL build
(`DEMO_DEATH`) to trigger death.
