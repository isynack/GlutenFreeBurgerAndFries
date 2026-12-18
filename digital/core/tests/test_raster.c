#include "platform.h"
#include "raster.h"
#include <assert.h>
#include <stdio.h>

#define RED 0xF800u
#define GREEN 0x07E0u

/* Fake platform: emulated LCD memory */
static uint16_t fb[SCREEN_HEIGHT][SCREEN_WIDTH];
static int rows_sent;

void platform_draw_row(uint8_t y, uint8_t x0, uint8_t x1,
                       const uint16_t *line) {
    assert(y < SCREEN_HEIGHT);
    assert(x0 <= x1 && x1 < SCREEN_WIDTH);
    for (uint8_t x = x0; x <= x1; x++)
        fb[y][x] = line[x];
    rows_sent++;
}

static RasterTri tri(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2,
                     int16_t y2, uint16_t z, uint16_t color) {
    RasterTri t = {
        .x = {x0, x1, x2}, .y = {y0, y1, y2}, .z = {z, z, z}, .color = color};
    return t;
}

static int count(uint16_t color) {
    int n = 0;
    for (unsigned y = 0; y < SCREEN_HEIGHT; y++)
        for (unsigned x = 0; x < SCREEN_WIDTH; x++)
            n += fb[y][x] == color;
    return n;
}

/* Draw one frame of n triangles */
static void frame(const RasterTri *t, int n) {
    rows_sent = 0;
    raster_begin();
    for (int i = 0; i < n; i++)
        raster_add(&t[i]);
    raster_end(NULL, NULL);
}

/* Two empty frames erase everything and leave no dirty spans */
static void reset(void) {
    frame(NULL, 0);
    frame(NULL, 0);
    assert(count(RASTER_BG_COLOR) == SCREEN_WIDTH * SCREEN_HEIGHT);
}

static void test_single_triangle(void) {
    printf("Testing single triangle coverage...\n");
    reset();

    // row y covers x in [0, 10 - y), 10 + 9 + ... + 1 pixels
    RasterTri t = tri(0, 0, 10, 0, 0, 10, 1000, RED);
    frame(&t, 1);
    assert(count(RED) == 55);
    assert(fb[0][0] == RED && fb[0][9] == RED && fb[0][10] != RED);
    assert(fb[9][0] == RED && fb[10][0] != RED);
    assert(rows_sent == 10);
}

static void test_shared_edge(void) {
    printf("Testing shared edge, no gaps or double pixels...\n");
    reset();

    RasterTri a = tri(0, 0, 37, 5, 21, 40, 1000, RED);
    RasterTri b = tri(0, 0, 21, 40, -3, 29, 1000, GREEN);
    frame(&a, 1);
    int n_a = count(RED);
    frame(&b, 1);
    int n_b = count(GREEN);

    RasterTri both[2] = {a, b};
    frame(both, 2);
    // equal depth keeps the first, so a shared pixel would lose a green
    assert(count(RED) == n_a);
    assert(count(GREEN) == n_b);

    // the union is a convex quad, so each row is one unbroken run
    for (unsigned y = 0; y < SCREEN_HEIGHT; y++) {
        unsigned x = 0;
        while (x < SCREEN_WIDTH && fb[y][x] == RASTER_BG_COLOR)
            x++;
        while (x < SCREEN_WIDTH && fb[y][x] != RASTER_BG_COLOR)
            x++;
        while (x < SCREEN_WIDTH && fb[y][x] == RASTER_BG_COLOR)
            x++;
        assert(x == SCREEN_WIDTH);
    }
}

static void test_depth(void) {
    printf("Testing depth s.th nearest wins in any order...\n");
    reset();

    RasterTri near = tri(10, 10, 60, 10, 10, 60, 1000, RED);
    RasterTri far = tri(0, 0, 80, 0, 0, 80, 5000, GREEN);

    RasterTri order1[2] = {near, far};
    frame(order1, 2);
    assert(fb[20][20] == RED);
    assert(fb[5][5] == GREEN);

    RasterTri order2[2] = {far, near};
    frame(order2, 2);
    assert(fb[20][20] == RED);
    assert(fb[5][5] == GREEN);
}

static void test_intersecting(void) {
    printf("Testing intersecting triangles with sloped depth...\n");
    reset();

    // a gets nearer to the right, b is flat, they cross at x = 50
    RasterTri a = {.x = {0, 100, 0},
                   .y = {0, 0, 100},
                   .z = {6000, 2000, 6000},
                   .color = RED};
    RasterTri b = tri(0, 0, 100, 0, 0, 100, 4000, GREEN);
    RasterTri both[2] = {a, b};
    frame(both, 2);
    assert(fb[10][20] == GREEN);
    assert(fb[10][80] == RED);
}

static void test_erase(void) {
    printf("Testing dirty spans erase and skip...\n");
    reset();

    RasterTri t = tri(10, 10, 50, 10, 10, 50, 1000, RED);
    frame(&t, 1);
    assert(count(RED) > 0);

    // moved: old pixels erased, rows of both frames sent
    RasterTri moved = tri(30, 30, 70, 30, 30, 70, 1000, RED);
    frame(&moved, 1);
    assert(fb[12][12] == RASTER_BG_COLOR);
    assert(fb[32][32] == RED);
    assert(rows_sent == 60); // rows 10 .. 69

    frame(NULL, 0);
    assert(count(RASTER_BG_COLOR) == SCREEN_WIDTH * SCREEN_HEIGHT);
    assert(rows_sent == 40);

    frame(NULL, 0);
    assert(rows_sent == 0); // empty in both frames
}

static void test_clipping(void) {
    printf("Testing off screen vertices...\n");
    reset();

    // covers the whole screen with every vertex off screen
    RasterTri big = tri(-30000, -500, 30000, -500, 80, 30000, 1000, RED);
    frame(&big, 1);
    assert(count(RED) == SCREEN_WIDTH * SCREEN_HEIGHT);

    RasterTri gone = tri(-50, -50, -10, -50, -50, -10, 1000, GREEN);
    raster_begin();
    raster_add(&gone);
    raster_end(NULL, NULL);
    assert(count(GREEN) == 0);
}

#define BLUE 0x001Fu
#define WHITE 0xFFFFu

static void blue_row(uint8_t y, uint16_t *line) {
    (void)y;
    for (unsigned x = 0; x < SCREEN_WIDTH; x++)
        line[x] = BLUE;
}

static void dot_row(uint8_t y, uint16_t *line) {
    if (y == 20)
        line[20] = WHITE;
}

static void test_background_overlay(void) {
    printf("Testing background and overlay rows...\n");
    reset();

    RasterTri t = tri(10, 10, 50, 10, 10, 50, 1000, RED);
    rows_sent = 0;
    raster_begin();
    raster_add(&t);
    raster_end(blue_row, dot_row);
    assert(rows_sent == SCREEN_HEIGHT); // every row in full
    assert(fb[0][0] == BLUE && fb[60][100] == BLUE);
    assert(fb[12][12] == RED);   // triangle over the background
    assert(fb[20][20] == WHITE); // overlay over the triangle

    // dropping the background erases all of it
    frame(NULL, 0);
    assert(count(RASTER_BG_COLOR) == SCREEN_WIDTH * SCREEN_HEIGHT);
}

static void test_drop(void) {
    printf("Testing dropped triangles...\n");
    reset();

    RasterTri t[RASTER_MAX_TRIS + 6];
    for (int i = 0; i < RASTER_MAX_TRIS + 6; i++)
        t[i] = tri(0, 0, 10, 0, 0, 10, 1000, RED);
    frame(t, RASTER_MAX_TRIS + 6);
    assert(raster_dropped() == 6);
}

int main(void) {
    test_single_triangle();
    test_shared_edge();
    test_depth();
    test_intersecting();
    test_erase();
    test_clipping();
    test_background_overlay();
    test_drop();
    printf("All raster tests passed.\n");
    return 0;
}
