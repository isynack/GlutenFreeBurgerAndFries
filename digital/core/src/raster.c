#include "raster.h"
#include "platform.h"
#include <stdint.h>

#define WIDTH ((int16_t)SCREEN_WIDTH)
#define HEIGHT ((int16_t)SCREEN_HEIGHT)

/* Vertex x and y are clamped to +-COORD_MAX s.th. all setup math fits in
   int32_t. Could change triangles with a vertex far off screen. */
#define COORD_MAX 1024

/* Edge x positions in 16.16 fixed point */
#define XF_ONE ((int32_t)65536)

/* Depth: S3L z >> Z_SHIFT is 12 bits (32 steps per S3L unit), interpolated
   with ZF fractional bits */
#define Z_SHIFT 4
#define ZF_ONE ((int32_t)64)
#define Z_MAX (4095 * ZF_ONE)
#define Z_FAR 0xFFFFu // depth line value of a pixel nothing covers yet

/*
 * Triangle after setup is 36 B.
 * Vertices are sorted top to bottom. Rows y0 <= y < y2 are covered:
 * long edge 0 -> 2, short edges 0 -> 1 above y1 and 1 -> 2 below.
 */
typedef struct {
    int16_t y0, y1, y2;
    int16_t x0, x1;           // x of the top and middle vertex
    int32_t dx02, dx01, dx12; // edge slopes, 16.16 px per row
    int32_t z0;               // depth of the top vertex, ZF
    int32_t dz02;             // depth slope along the long edge, ZF per row
    int32_t dzdx;             // depth slope along a row, ZF per px
    uint16_t color;
} Tri;

static Tri s_tris[RASTER_MAX_TRIS];
static uint8_t s_count;
static uint16_t s_dropped;

/* The row being built */
static uint16_t s_line[SCREEN_WIDTH];
static uint16_t s_depth[SCREEN_WIDTH];

/*
 * Covered columns [x0, x1) of each row in the previous frame.
 * These are empty when x0 >= x1. Zero init is empty bc the platform clears the
 * screen once.
 */
static uint8_t s_prev_x0[SCREEN_HEIGHT];
static uint8_t s_prev_x1[SCREEN_HEIGHT];

static int16_t clamp_coord(int16_t v) {
    if (v < -COORD_MAX)
        return -COORD_MAX;
    if (v > COORD_MAX)
        return COORD_MAX;
    return v;
}

static int32_t clamp32(int32_t v, int32_t lo, int32_t hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

/* First pixel center at or right of a 16.16 x, clamped to [0, WIDTH] */
static int16_t ceil_px(int32_t x) {
    x = clamp32(x, 0, WIDTH * XF_ONE);
    return (int16_t)((x + XF_ONE - 1) / XF_ONE);
}

void raster_begin(void) {
    s_count = 0;
    s_dropped = 0;
}

void raster_add(const RasterTri *t) {
    uint8_t a = 0, b = 1, c = 2, tmp;
    int16_t xa, ya, xb, yb, xc, yc;
    int32_t za, zb, zc, area2, dzdx;
    Tri *s;

    // sort vertices top to bottom
    if (t->y[b] < t->y[a]) {
        tmp = a;
        a = b;
        b = tmp;
    }
    if (t->y[c] < t->y[b]) {
        tmp = b;
        b = c;
        c = tmp;
    }
    if (t->y[b] < t->y[a]) {
        tmp = a;
        a = b;
        b = tmp;
    }

    xa = clamp_coord(t->x[a]);
    ya = clamp_coord(t->y[a]);
    xb = clamp_coord(t->x[b]);
    yb = clamp_coord(t->y[b]);
    xc = clamp_coord(t->x[c]);
    yc = clamp_coord(t->y[c]);

    // no rows on screen
    if (ya == yc || yc <= 0 || ya >= HEIGHT)
        return;
    // no columns on screen
    if ((xa <= 0 && xb <= 0 && xc <= 0) ||
        (xa >= WIDTH && xb >= WIDTH && xc >= WIDTH))
        return;

    // twice the signed area, zero for a line
    area2 = (int32_t)(xb - xa) * (yc - ya) - (int32_t)(xc - xa) * (yb - ya);
    if (area2 == 0)
        return;

    if (s_count >= RASTER_MAX_TRIS) {
        s_dropped++;
        return;
    }

    za = t->z[a] >> Z_SHIFT;
    zb = t->z[b] >> Z_SHIFT;
    zc = t->z[c] >> Z_SHIFT;

    /* Depth plane slope along x. Numerator is at most 2^24 * ZF_ONE = 2^30
       with 12 bit depth and 11 bit coordinate differences. */
    dzdx = ((zb - za) * (yc - ya) - (zc - za) * (yb - ya)) * ZF_ONE / area2;

    s = &s_tris[s_count++];
    s->y0 = ya;
    s->y1 = yb;
    s->y2 = yc;
    s->x0 = xa;
    s->x1 = xb;
    s->dx02 = (int32_t)(xc - xa) * XF_ONE / (yc - ya);
    s->dx01 = yb > ya ? (int32_t)(xb - xa) * XF_ONE / (yb - ya) : 0;
    s->dx12 = yc > yb ? (int32_t)(xc - xb) * XF_ONE / (yc - yb) : 0;
    s->z0 = za * ZF_ONE;
    s->dz02 = (zc - za) * ZF_ONE / (yc - ya);
    // thin slivers get huge slopes, keep dzdx * px inside int32_t
    s->dzdx = clamp32(dzdx, -Z_MAX, Z_MAX);
    s->color = t->color;
}

/*
 * Draw row y of a triangle into the line, keeping the nearest pixel.
 * Pixel x covered if left <= x < right.
 * Thus, triangles sharing an edge don't draw the same pixel or have a gap!
 * This grows [*x0, *x1) to cover the drawn pixels.
 */
static void draw_span(const Tri *t, int16_t y, int16_t *x0, int16_t *x1) {
    int32_t x_long, x_short, z;
    int16_t first, end, x_long_px, x;

    x_long = t->x0 * XF_ONE + (y - t->y0) * t->dx02;
    if (y < t->y1)
        x_short = t->x0 * XF_ONE + (y - t->y0) * t->dx01;
    else
        x_short = t->x1 * XF_ONE + (y - t->y1) * t->dx12;

    if (x_long < x_short) {
        first = ceil_px(x_long);
        end = ceil_px(x_short);
    } else {
        first = ceil_px(x_short);
        end = ceil_px(x_long);
    }
    if (first >= end)
        return;

    // depth on the long edge and along the row to the first pixel
    x_long_px = (int16_t)((x_long + XF_ONE / 2) >> 16); // arithmetic shift
    z = t->z0 + (y - t->y0) * t->dz02 + (first - x_long_px) * t->dzdx;

    for (x = first; x < end; x++, z += t->dzdx) {
        uint16_t depth = (uint16_t)(z < 0 ? 0 : z / ZF_ONE);

        if (depth < s_depth[x]) {
            s_depth[x] = depth;
            s_line[x] = t->color;
        }
    }

    if (first < *x0)
        *x0 = first;
    if (end > *x1)
        *x1 = end;
}

void raster_end(RasterRowFn background, RasterRowFn overlay) {
    int16_t y, x, x0, x1, send0, send1;
    uint8_t i;
    uint8_t drawn; // row has triangle, depth line is valid
    uint8_t full = background || overlay; // send every row in full

    for (y = 0; y < HEIGHT; y++) {
        x0 = WIDTH; // empty
        x1 = 0;
        drawn = 0;

        if (background)
            background((uint8_t)y, s_line);
        else if (full)
            for (x = 0; x < WIDTH; x++)
                s_line[x] = RASTER_BG_COLOR;

        for (i = 0; i < s_count; i++) {
            const Tri *t = &s_tris[i];

            if (y < t->y0 || y >= t->y2)
                continue;
            if (!drawn) {
                for (x = 0; x < WIDTH; x++)
                    s_depth[x] = Z_FAR;
                drawn = 1;
            }
            draw_span(t, y, &x0, &x1);
        }

        if (full) {
            if (overlay)
                overlay((uint8_t)y, s_line);
            // a later frame without background erases the whole row
            s_prev_x0[y] = 0;
            s_prev_x1[y] = (uint8_t)WIDTH;
            platform_draw_row((uint8_t)y, 0, (uint8_t)(WIDTH - 1), s_line);
            continue;
        }

        // send union of this frame's and last frame's covered columns
        send0 = x0;
        send1 = x1;
        if (s_prev_x0[y] < s_prev_x1[y]) {
            if (s_prev_x0[y] < send0)
                send0 = s_prev_x0[y];
            if (s_prev_x1[y] > send1)
                send1 = s_prev_x1[y];
        }

        if (x0 < x1) {
            s_prev_x0[y] = (uint8_t)x0;
            s_prev_x1[y] = (uint8_t)x1;
        } else {
            s_prev_x0[y] = 0;
            s_prev_x1[y] = 0;
        }

        if (send0 >= send1)
            continue; // empty for both frames

        // erase what no triangle covered
        for (x = send0; x < send1; x++)
            if (!drawn || s_depth[x] == Z_FAR)
                s_line[x] = RASTER_BG_COLOR;

        platform_draw_row((uint8_t)y, (uint8_t)send0, (uint8_t)(send1 - 1),
                          s_line);
    }
}

uint16_t raster_dropped(void) { return s_dropped; }
