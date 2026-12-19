/*
 * Row-based rasterizer
 *
 * S3L passes projected triangles during S3L_drawScene().
 * raster_end() builds a frame one row at a time in a color line and a depth line
 * and sends each row just ONCE with platform_draw_row().
 * The depth line gives correct visibility without sorting so no pixel is sent twice.
 *
 * Usage per frame:
 *   raster_begin();
 *   S3L_drawScene(scene); // S3L_TRIANGLE_FUNCTION calls raster_add()
 *   raster_end();
 */
#ifndef RASTER_H
#define RASTER_H
#include <stdint.h>

/* Maximum triangles per frame. Extras are dropped (and counted) */
#define RASTER_MAX_TRIS 80

/* Color of the pixels that are not covered by any triangle */
#define RASTER_BG_COLOR 0x0000u

typedef struct {
    int16_t x[3], y[3]; // screen pixels which may be off screen
    uint16_t z[3];      // S3L depth where larger is farther
    uint16_t color;     // rgb565 flat per tri
} RasterTri;

/*
 * Start a frame by forgetting the previous frame's triangles.
 */
void raster_begin(void);

/*
 * Add a triangle for this frame. Triangles fully off screen or without area
 * are skipped. When RASTER_MAX_TRIS is reached, the triangle is dropped and
 * counted.
 *
 * @param t Raster triangle to add, copied
 */
void raster_add(const RasterTri *t);

/*
 * Draws into one row.
 *
 * @param y Row (0 .. SCREEN_HEIGHT - 1)
 * @param line Row of SCREEN_WIDTH RGB565 pixels to draw into
 */
typedef void (*RasterRowFn)(uint8_t y, uint16_t *line);

/*
 * Rasterize all triangles and send each row with platform_draw_row().
 *
 * Without a background or overlay only the changed part of each row is sent.
 * Pixels drawn last frame but not this frame are sent as RASTER_BG_COLOR.
 * This way the screen never needs a separate clear!
 *
 * With either one every row is sent in full, as both may change any pixel.
 *
 * @param background Fills the whole row behind the triangles, NULL for
 * RASTER_BG_COLOR
 * @param overlay Draws over the triangles, NULL for none
 */
void raster_end(RasterRowFn background, RasterRowFn overlay);

/*
 * Debugging
 *
 * @return Triangles dropped this frame because the array was full
 */
uint16_t raster_dropped(void);

#endif
