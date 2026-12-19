#include "audio.h"
#ifdef GFBAF_AUTOPLAY
#include "autoplay.h"
#endif
#include "backdrop.h"
#include "collision.h"
#include "demo_course.h"
#include "fp_math.h"
#include "physics.h"
#include "platform.h"
#include "raster.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
// #include <sys/types.h>

/* setup the renderer */

#define TEXTURES 1 // whether to use textures for the level
#define FOG 1

#define S3L_RESOLUTION_X SCREEN_WIDTH
#define S3L_RESOLUTION_Y SCREEN_HEIGHT

#define S3L_NEAR (S3L_F / 5)

#define S3L_USE_WIDER_TYPES 0
#define S3L_SORT 0 // raster.c resolves visibility using a depth line

#define S3L_FLAT 0
#define S3L_NEAR_CROSS_STRATEGY 0
#define S3L_PERSPECTIVE_CORRECTION 0 // affine removing per-seg 32b division
#define S3L_STENCIL_BUFFER 0
#define S3L_Z_BUFFER 0

#define S3L_PIXEL_FUNCTION draw_pixel
#define S3L_TRIANGLE_FUNCTION emit_triangle

#include "renderer.h"

#define DELTA_TIME LEVEL_TICK_MS
#define MAX_FRAME_TIME 200u
/* The camera looks along the hill from behind and above the ball */
#define PITCH 12
#define FOCAL 150
#define CAMERA_UP 26 // camera height above the ball's centre, in px
#define CAMERA_HEIGHT (CAMERA_UP + 3) // ... above the platform tops
#define CAMERA_BACK 56
#define CAMERA_FOLLOW                                                          \
    3 // of 5: how much of the ball's sideways position the camera takes
#define CAMERA_RISE 3  // of 5: how much of the ball's height the camera takes
#define BOOST_TICKS 30 // must match boost_ticks in demo_course.c
#define ZOOM_OUT 10    // percent the focal length shrinks at the boost peak
#define ZOOM_PEAK 5    // ticks to reach the peak; the rest is the ease back
#define CLIP_BEHIND 40 // platforms are cut this far behind the ball, off screen

#define DEADZONE_RANGE 16
#define DEADZONE_MIN (512 - DEADZONE_RANGE)
#define DEADZONE_MAX (512 + DEADZONE_RANGE)

static GameState game;
static unsigned requests;

void demo_request(DemoAction action) { requests |= (unsigned)action; }
const GameState *demo_state(void) { return &game; }
static uint16_t s_last_ms;
static uint32_t s_tick_accumulator;
static uint16_t s_prev_buttons;

/* Positions use the same 64 units per world pixel as the physics engine.
 * Platforms and ramps are unit meshes stretched by each model's scale. */
#define PAD_VIS 3
#define COIN_VIS 5
#define TUNNEL_VIS 2
#define BLOCK_VIS 4
enum {
    BALL,
    COIN,
    SLAB = COIN + COIN_VIS,
    WEDGE = SLAB + PAD_VIS,
    TUNNEL = WEDGE + PAD_VIS,
    BLOCK = TUNNEL + TUNNEL_VIS,
    MODEL_COUNT = BLOCK + BLOCK_VIS
};
static S3L_Scene scene;
static S3L_Model3D models[MODEL_COUNT];
static const S3L_Unit ball_vertices[] = {ICOSPHERE_VERTICES(384L)};
static const S3L_Index ball_faces[] = {ICOSPHERE_TRIANGLES};
/* Cube of half size S3L_F. Its triangles: 0-1 near, 2-3 right, 6-7 left,
 * 8-9 top (the far one, 4-5, faces away from the camera). */
static const S3L_Unit slab_vertices[] = {S3L_CUBE_VERTICES(2 * S3L_F)};
static const S3L_Index slab_faces[] = {S3L_CUBE_TRIANGLES};
/* The same cube with its near top edge dropped to the base: a ramp that
 * climbs along +z, from y = 0 to y = S3L_F. */
#define WF S3L_F
static const S3L_Unit wedge_vertices[] = {WF,  0,   -WF, -WF, 0,  -WF, WF, 0,
                                          -WF, -WF, 0,   -WF, WF, 0,   WF, -WF,
                                          0,   WF,  WF,  WF,  WF, -WF, WF, WF};
/* right, left, slope x2, back x2 */
static const S3L_Index wedge_faces[] = {2, 4, 6, 1, 7, 5, 6, 3, 2,
                                        7, 3, 6, 4, 5, 6, 7, 6, 5};
/* Canopy: a unit tunnel, x -F..F, y 0..F, z -F..F, open at both ends, walls
 * F/5 and roof F/4 thick. Near ring first (A..H), the same again at the far
 * end. Only what the camera can see from behind and above is built: the roof
 * and the near ring. */
#define TA (S3L_F / 5)
#define TB (S3L_F / 4)
static const S3L_Unit tunnel_vertices[] = {
    -WF,     0,   -WF,     -WF,     WF,       -WF,     WF,  WF,
    -WF,     WF,  0,       -WF,     -WF + TA, 0,       -WF, -WF + TA,
    WF - TB, -WF, WF - TA, WF - TB, -WF,      WF - TA, 0,   -WF,
    -WF,     0,   WF,      -WF,     WF,       WF,      WF,  WF,
    WF,      WF,  0,       WF,      -WF + TA, 0,       WF,  -WF + TA,
    WF - TB, WF,  WF - TA, WF - TB, WF,       WF - TA, 0,   WF};
/* roof (2), near ring: left wall, roof, right wall (2 each), then the outer
 * walls (2 each) and inner walls (2 each). Drawn from both sides. */
static const S3L_Index tunnel_faces[] = {
    10, 1, 2,  9,  1, 10, 1,  5, 4,  1,  4, 0, 1,  2, 6,  1,
    6,  5, 6,  2,  3, 6,  3,  7, 0,  1,  9, 0, 9,  8, 3,  2,
    10, 3, 10, 11, 4, 5,  13, 4, 13, 12, 7, 6, 14, 7, 14, 15};
/* A coin is a diamond, two triangles, seen from both sides. A gentle yaw keeps
 * the gold face readable. */
static const S3L_Unit coin_vertices[] = {192,  0, 0, 0, 192,  0,
                                         -192, 0, 0, 0, -192, 0};
static const S3L_Index coin_faces[] = {0, 1, 2, 0, 2, 3};
/* A bobbing block is a spike: a tetrahedron without its base, from y = 0 to 2 * WF.
 * Seen from both sides. */
static const S3L_Unit spike_vertices[] = {-WF, 0, -WF, WF, 0, -WF, 0, 0, WF, 0, 2 * WF, 0};
static const S3L_Index spike_faces[] = {0, 1, 3, 1, 2, 3, 2, 0, 3};
static uint8_t block_kind[BLOCK_VIS];
static uint16_t distance_fp;
static int32_t camera_y; // smoothed camera height, S3L units
static bool camera_fresh;
static PlayerRef player_ref;

#ifdef GFBAF_AUTOPLAY
/* Host builds only: AUTOPLAY=<mode> steers with tools/sweep's policy (default 1, worst edge).
 * AUTOSEED=<n> replays the sweep's seed n. */
static int autoplay_mode = -1;
static uint16_t autoplay_seed;
static void autoplay_init(void) {
    const char *m = getenv("AUTOPLAY"), *s = getenv("AUTOSEED");
    if (!m) return;
    autoplay_mode = *m ? atoi(m) : AUTOPLAY_WORST_EDGE;
    if (s) autoplay_seed = (uint16_t)((unsigned)atoi(s) * 2654435761u >> 7) | 1u;
}
#endif

static void start_run(void) {
    requests = 0;
    distance_fp = 0;
    camera_fresh = true;
    game_reset(&game);
#ifdef GFBAF_AUTOPLAY
    if (autoplay_mode >= 0 && autoplay_seed) demo_course_seed(autoplay_seed);
#endif
    if (!demo_start(&player_ref)) {
        game.phase = GAME_ERROR;
        return;
    }
    physics_set_scroll_speed(game.progress.speed);
}

void init_core(void) {
    s_last_ms = platform_get_ticks();
    s_tick_accumulator = 0;
    s_prev_buttons = 0;
#ifdef GFBAF_AUTOPLAY
    autoplay_init();
#endif
    start_run();
    S3L_model3DInit(ball_vertices, 12, ball_faces, 20, &models[BALL]);
    for (unsigned i = COIN; i < SLAB; ++i) {
        S3L_model3DInit(coin_vertices, 4, coin_faces, 2, &models[i]);
        models[i].config.backfaceCulling = 0;
    }
    for (unsigned i = SLAB; i < WEDGE; ++i)
        S3L_model3DInit(slab_vertices, 8, slab_faces, 12, &models[i]);
    for (unsigned i = WEDGE; i < TUNNEL; ++i)
        S3L_model3DInit(wedge_vertices, 8, wedge_faces, 6, &models[i]);
    for (unsigned i = TUNNEL; i < BLOCK; ++i) {
        S3L_model3DInit(tunnel_vertices, 16, tunnel_faces, 16, &models[i]);
        models[i].config.backfaceCulling = 0;
    }
    for (unsigned i = BLOCK; i < MODEL_COUNT; ++i)
        S3L_model3DInit(slab_vertices, 8, slab_faces, 12, &models[i]);
    S3L_sceneInit(models, MODEL_COUNT, &scene);
    scene.camera.focalLength = FOCAL * S3L_F / (SCREEN_WIDTH / 2);
    camera_y = PX_TO_FP(CAMERA_UP);
    scene.camera.transform.translation.y = PX_TO_FP(CAMERA_UP);
    scene.camera.transform.translation.z = -PX_TO_FP(CAMERA_BACK);
    scene.camera.transform.rotation.x = -PITCH;
}

static void game_tick(const PlatformInput *in) {
    unsigned actions = requests;
    requests = 0;
    if (game.phase != GAME_RUNNING)
        return;

    // stick x 0 -> 1024 middle 512
    // 448 - 576 as deadband
    int16_t steering = 0;
    int16_t x = (int16_t)in->l_stick_x;
    // If x less than deadband, subtracting deadband makes it negative, so we
    // steer the other way
    if (x < DEADZONE_MIN) {
        steering = (x - DEADZONE_MIN) >> 4;
    } else if (x > DEADZONE_MAX) {
        steering = (x - DEADZONE_MAX) >> 4;
    }
    steering = -steering;
#ifdef GFBAF_AUTOPLAY
    if (autoplay_mode >= 0)
        steering = autoplay_steer(autoplay_mode, physics_get_player_by_ref(player_ref));
#endif

    if (!demo_prepare(player_ref, steering)) {
        game.phase = GAME_ERROR;
        physics_set_scroll_speed(0);
        return;
    }
    distance_fp = (uint16_t)(distance_fp + (uint16_t)game.progress.speed);
    tick_physics();
    if (actions & DEMO_LEVEL)
        game.progress.ticks = LEVEL_TICKS - 1u;
    /* Running into the front of a platform is the one way to die besides
     * falling: the ball gets shoved back off z = 0. */
    GameCue cue = game_after_physics_with_events(
        &game, player_ref, PX_TO_FP(16), (actions & DEMO_COIN) != 0,
        (actions & DEMO_DEATH) != 0 || demo_crashed(player_ref));
    if (cue != CUE_NONE)
        platform_play_cue(cue);
    if (cue == CUE_DEATH)
        platform_music(false);
}
static uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
    return rgb888_to_rgb_565(r, g, b);
}

/*
 * Look: dark surfaces with light lines, after TRON.
 *   platforms  near-black navy, with cyan edge lines, blue lane lines and a grid
 *   ramps      dark amber, with orange chevrons and yellow edges
 *   blocks     sliders red cubes, bobbers magenta spikes, static ones white cubes
 *   tunnels    violet
 *   backdrop   a deeper blue grid than the lines on the platforms
 * A platform's top and a ramp's slope are drawn flat in a colour of their own
 * and the lines are put on them a row at a time afterwards (see decorate_row),
 * which costs no triangles. Each slot has its own shade of the body colour so
 * a line is only ever put on its own surface.
 */
static uint16_t pad_body(unsigned slot) { return rgb(12, 24, (uint8_t)(56 + 8 * slot)); }
static uint16_t ramp_body(unsigned slot) { return rgb((uint8_t)(48 + 8 * slot), 22, 0); }

/* Flat color of one triangle */
static uint16_t shade(S3L_Index model, S3L_Index tri) {
    if (model == BALL) {
        /* Alternating facets make rotation readable at this resolution. */
        uint8_t facet = (uint8_t)(tri % 5);
        if (facet == 0)
            return rgb(222, 255, 255);
        return rgb(30, (uint8_t)(80 + facet * 36), 250);
    }
    if (model < SLAB) {
        if (tri < 2)
            return rgb(255, 246, 144);
        return tri >= 4 ? rgb(245, 145, 12) : rgb(255, 208, 32);
    }
    if (model < WEDGE) {
        switch (tri / 2u) {
        case 4:
            return pad_body(model - SLAB); // top
        case 0:
            return rgb(20, 52, 112); // near end
        default:
            return rgb(8, 18, 46); // sides
        }
    }
    if (model < TUNNEL) /* slope is its own colour, sides are dark */
        return tri >= 2 && tri < 4 ? ramp_body(model - WEDGE) : rgb(78, 34, 0);
    if (model < BLOCK) /* canopy: roof, ring, outer walls, inner walls */
        return tri < 2    ? rgb(96, 64, 190)
               : tri < 8  ? rgb(170, 130, 255)
               : tri < 12 ? rgb(66, 40, 140)
                          : rgb(24, 14, 70);
    switch (block_kind[model - BLOCK]) {
    case BLOCK_BOB: /* spike */
        return tri == 0 ? rgb(255, 0, 200) : tri == 1 ? rgb(190, 0, 150) : rgb(255, 120, 235);
    case BLOCK_STATIC: /* white: top, near face, sides */
        return tri / 2u == 4 ? rgb(255, 255, 255) : tri / 2u == 0 ? rgb(214, 226, 252) : rgb(116, 132, 176);
    default: /* red */
        return tri / 2u == 4 ? rgb(255, 128, 112) : tri / 2u == 0 ? rgb(255, 36, 60) : rgb(150, 0, 36);
    }
}

/* S3L depth to the raster's 16 bits, far depths saturate */
static uint16_t depth_to_u16(S3L_Unit z) {
    return z > 0xFFFF ? 0xFFFFu : (uint16_t)z;
}

/* The four screen corners of a platform's top and of a ramp's slope, near left,
 * near right, far right, far left, as they were projected this frame */
typedef struct {
    int16_t x[4], y[4];
    int16_t z[4];   /* depth / 32 */
    uint8_t have; /* bit 0: first triangle seen, bit 1: second */
} Face;
static Face top_face[PAD_VIS], slope_face[PAD_VIS];

static void capture(Face *f, unsigned corner, S3L_Vec4 p) {
    f->x[corner] = (int16_t)p.x;
    f->y[corner] = (int16_t)p.y;
    S3L_Unit depth = p.z >> 5;
    f->z[corner] = (int16_t)(depth > 0x7FFF ? 0x7FFF : depth);
}

/*
 * S3L_TRIANGLE_FUNCTION: receives every visible projected triangle from
 * S3L_drawScene(). x and y are already screen pixels (S3L_ScreenCoord, 16 bit)
 * and z is clamped to S3L_NEAR or farther.
 */
static inline void emit_triangle(S3L_Vec4 p0, S3L_Vec4 p1, S3L_Vec4 p2,
                                 S3L_Index model, S3L_Index tri) {
    /* The cube's top is triangles (FR, NL, NR) and (FL, NL, FR). So is the wedge's slope. */
    Face *face = 0;
    if (model >= SLAB && model < WEDGE && (tri == 8 || tri == 9))
        face = &top_face[model - SLAB];
    else if (model >= WEDGE && model < TUNNEL && (tri == 2 || tri == 3))
        face = &slope_face[model - WEDGE];
    if (face) {
        if (tri & 1u) { /* 3 or 9: the second one */
            capture(face, 3, p0); /* FL */
            face->have |= 2;
        } else {
            capture(face, 2, p0); /* FR */
            capture(face, 0, p1); /* NL */
            capture(face, 1, p2); /* NR */
            face->have |= 1;
        }
    }
    RasterTri t = {
        .x = {(int16_t)p0.x, (int16_t)p1.x, (int16_t)p2.x},
        .y = {(int16_t)p0.y, (int16_t)p1.y, (int16_t)p2.y},
        .z = {depth_to_u16(p0.z), depth_to_u16(p1.z), depth_to_u16(p2.z)},
        .color = shade(model, tri),
    };
    raster_add(&t);
}

/*
 * S3L_PIXEL_FUNCTION: required by renderer.h for S3L_drawTriangle(), which
 * is still compiled but never called. Drawing goes through emit_triangle().
 */
static void draw_pixel(S3L_PixelInfo *p) { (void)p; }

/* Floor depth (world pixels * FP_SCALE) under screen offset dy from center,
 * where ray = sn * FOCAL + cs * dy > 0 */
static int32_t floor_z(int32_t sn, int32_t cs, int dy, int32_t ray) {
    return CAMERA_HEIGHT * (cs * FOCAL - sn * dy) * FP_SCALE / ray;
}

/* Raster background: the static neon grid. It is a floor plane as seen by the
 * scene camera, mirrored about the horizon for the ceiling. The models are
 * rasterized over it. */
#define GRID 16 // world pixels between grid lines
#define GRID_SCROLL_DIV 4
static void grid_row(uint8_t y, uint16_t *line) {
    const int32_t sn = S3L_sin(PITCH), cs = S3L_cos(PITCH);
    /* Row where the camera pitch puts the horizon */
    const int horizon = (int)SCREEN_HEIGHT / 2 - (int)(FOCAL * sn / cs);
    /* Grid row: the floor row itself, or its mirror above the horizon. A
     * horizontal line crosses a row when the floor depth passes a multiple
     * of GRID since the row above, so the horizon fills in. */
    int gy = (int)y < horizon ? 2 * horizon - (int)y : (int)y;
    int gdy = gy - (int)SCREEN_HEIGHT / 2;
    int32_t gray = sn * FOCAL + cs * gdy, gabove = gray - cs;
    uint8_t hline = gy == horizon;
    uint16_t spacing = 0;
    if (gray > 0) {
        spacing =
            (uint16_t)((int32_t)GRID * 128 * gray / (CAMERA_HEIGHT * S3L_F));
        if (gabove > 0) {
            int32_t z0 = floor_z(sn, cs, gdy, gray);
            int32_t z1 = floor_z(sn, cs, gdy - 1, gabove);
            /* Past one cell per row, crossings are everywhere: thin them */
            if (z1 - z0 >= GRID * FP_SCALE)
                hline = (gy & 3) == 0;
            else {
                /* the lines come toward the camera at the speed of the
                 * platforms */
                int32_t scroll = distance_fp / GRID_SCROLL_DIV;
                hline = (z0 + scroll) / (GRID * FP_SCALE) !=
                        (z1 + scroll) / (GRID * FP_SCALE);
            }
        }
    }
    backdrop_row(line, (uint8_t)(gy - horizon), hline, spacing);
}

/* What decorate_row needs to know about each platform this frame */
typedef struct {
    bool valid;
    bool third;           // one lane: a single line down the middle
    int32_t front;        // the platform's front edge, world z
    int32_t z0, z1;       // the slab's ends (cut at the camera), world z
    int32_t rz0, rz1;     // the ramp's ends
} PadInfo;
static PadInfo pad_info[PAD_VIS];

/* Where a row of a face begins and ends: the scanline of the projected quad */
static bool face_extent(const Face *f, int y, int *xl, int *xr) {
    int32_t lo = 32767, hi = -32768;
    for (unsigned e = 0; e < 4; ++e) {
        unsigned b = (e + 1) & 3;
        int32_t ya = f->y[e], yb = f->y[b];
        if (ya == yb || y < (ya < yb ? ya : yb) || y >= (ya < yb ? yb : ya))
            continue;
        int32_t x = f->x[e] + (int32_t)(f->x[b] - f->x[e]) * (y - ya) / (yb - ya);
        lo = x < lo ? x : lo;
        hi = x > hi ? x : hi;
    }
    if (hi <= lo)
        return false;
    *xl = (int)(lo < 0 ? 0 : lo);
    *xr = (int)(hi > (int)SCREEN_WIDTH ? (int)SCREEN_WIDTH : hi);
    return *xr - *xl >= 3 && hi - lo < 4000;
}

/* How far along a face, Q8, a screen row is. Depth is perspective, so it is
 * 1/z that is linear down the screen. */
static int32_t face_depth_q8(const Face *f, int y) {
    int32_t yn = ((int32_t)f->y[0] + f->y[1]) / 2, yf = ((int32_t)f->y[2] + f->y[3]) / 2;
    int32_t zn = ((int32_t)f->z[0] + f->z[1]) / 2, zf = ((int32_t)f->z[2] + f->z[3]) / 2;
    if (yn == yf || zn < 1 || zf <= zn)
        return 0;
    int32_t t = ((int32_t)y - yn) * 256 / (yf - yn);
    t = t < 0 ? 0 : t > 256 ? 256 : t;
    int32_t z = zn * zf * 256 / ((256 - t) * zf + t * zn);
    return (z - zn) * 256 / (zf - zn);
}

/* World z of a screen row on a face, given the world z of its two ends */
static int32_t row_world_z(const Face *f, int y, int32_t z0, int32_t z1) {
    return z0 + (z1 - z0) * face_depth_q8(f, y) / 256;
}

#define LINE_CORE rgb(190, 255, 255)
#define LINE_EDGE rgb(0, 190, 250)
#define LINE_LANE rgb(0, 112, 206)
#define LINE_GRID rgb(0, 72, 150)
#define RAMP_BRIGHT rgb(255, 226, 70)
#define RAMP_CHEVRON rgb(255, 140, 0)

static void put(uint16_t *line, int x, uint16_t only, uint16_t color) {
    if (x >= 0 && x < (int)SCREEN_WIDTH && line[x] == only)
        line[x] = color;
}

/* A platform's top: edge lines with light running along them, lane lines,
 * and a grid a tile apart across it */
static void pad_row(unsigned k, uint8_t y, uint16_t *line) {
    const Face *f = &top_face[k];
    const PadInfo *pi = &pad_info[k];
    int xl, xr;
    if (f->have != 3 || !pi->valid || !face_extent(f, y, &xl, &xr))
        return;
    uint16_t body = pad_body(k);
    int w = xr - xl;
    int32_t za = row_world_z(f, y, pi->z0, pi->z1), zb = row_world_z(f, y + 1, pi->z0, pi->z1);
    int32_t tile = 12 * FP_SCALE;
    int32_t ca = (za - pi->front) / tile, cb = (zb - pi->front) / tile;
    bool cross = ca != cb && za - zb < 6 * FP_SCALE; /* not when the cells are thinner than 2 rows */
    if (cross)
        for (int x = xl; x < xr; ++x)
            put(line, x, body, LINE_GRID);
    /* lanes: a full platform is three, a narrow one gets a line down the middle */
    if (pi->third) {
        put(line, xl + w / 2, body, LINE_LANE);
    } else {
        put(line, xl + w / 3, body, LINE_LANE);
        put(line, xl + 2 * w / 3, body, LINE_LANE);
    }
    /* edges, 2 px wide when there's room. The light runs forward along them. */
    uint16_t core = ((ca + (int32_t)(distance_fp >> 8)) & 1) ? LINE_CORE : LINE_EDGE;
    int t = w > 40 ? 2 : 1;
    for (int i = 0; i < t; ++i) {
        put(line, xl + i, body, i ? LINE_EDGE : core);
        put(line, xr - 1 - i, body, i ? LINE_EDGE : core);
    }
}

/* A ramp's slope: chevrons pointing the way it throws you, and bright edges */
static void ramp_row(unsigned k, uint8_t y, uint16_t *line) {
    const Face *f = &slope_face[k];
    const PadInfo *pi = &pad_info[k];
    int xl, xr;
    if (f->have != 3 || !pi->valid || !face_extent(f, y, &xl, &xr))
        return;
    uint16_t body = ramp_body(k);
    int w = xr - xl;
    int32_t inv = 65536 / w;
    int32_t fq = face_depth_q8(f, y);
    int32_t phase = (int32_t)(distance_fp >> 6);
    for (int x = xl; x < xr; ++x) {
        if (line[x] != body)
            continue;
        int32_t u = (((int32_t)(x - xl) * inv) >> 8) - 128; /* -128 .. 128 across */
        int32_t tq = (fq * 3 + (u < 0 ? -u : u) * 3 / 4 - phase) & 255;
        if (tq < 84)
            line[x] = RAMP_CHEVRON;
    }
    put(line, xl, body, RAMP_BRIGHT);
    put(line, xr - 1, body, RAMP_BRIGHT);
    if (w > 14) {
        put(line, xl + 1, body, RAMP_BRIGHT);
        put(line, xr - 2, body, RAMP_BRIGHT);
    }
}

/* The lines are drawn over the models by what is left of a surface's own
 * colour, so the ball, a block or a ramp in front of it is never drawn over */
static void decorate_row(uint8_t y, uint16_t *line) {
    for (unsigned k = 0; k < PAD_VIS; ++k) {
        pad_row(k, y, line);
        ramp_row(k, y, line);
    }
}

/* Raster overlay: HUD over the models */
static void overlay_row(uint8_t y, uint16_t *line) {
    decorate_row(y, line);
    demo_overlay_row(&game, y, line);
    /* Death: whole frame turns to an inverted black and white negative. */
    if (game.phase == GAME_BARRIER || game.phase == GAME_FALL) {
        for (uint16_t x = 0; x < SCREEN_WIDTH; ++x) {
            uint16_t c = line[x];
            uint8_t r = (uint8_t)((c >> 8) & 0xF8);
            uint8_t g = (uint8_t)((c >> 3) & 0xFC);
            uint8_t b = (uint8_t)((c << 3) & 0xF8);
            uint8_t inv = (uint8_t)(255u - ((r + 2u * g + b) >> 2));
            line[x] = rgb(inv, inv, inv);
        }
        demo_game_over_row(y, line);
    }
}

static void place(unsigned index, Vector3 v) {
    models[index].config.visible = 1;
    models[index].transform.translation.x = v.x;
    models[index].transform.translation.y = -(int32_t)v.y;
    models[index].transform.translation.z = v.z;
}

/* Physics roll is a binary angle about z with y down. S3L wants 512 to the
 * turn. */
static S3L_Unit roll_to_s3l(angle_t roll) {
    return (S3L_Unit)(((int32_t)(int16_t)roll + 64) >> 7);
}

static void stretch(unsigned index, angle_t roll, int32_t sx, int32_t sy,
                    int32_t sz) {
    models[index].transform.rotation.z = roll_to_s3l(roll);
    models[index].transform.scale.x = sx;
    models[index].transform.scale.y = sy;
    models[index].transform.scale.z = sz;
}

static void render_frame(void) {
    const PhysicsObject *ball = physics_get_player_by_ref(player_ref);
    for (unsigned i = 0; i < MODEL_COUNT; ++i)
        models[i].config.visible = 0;
    scene.camera.transform.translation.x =
        ball ? ball->body.position.x * CAMERA_FOLLOW / 5 : 0;
    /* The camera rides with the ball's height, late: a platform that rises
     * under it is barely felt, and a drop to the next one is. */
    int32_t want = PX_TO_FP(CAMERA_UP) -
                   (ball ? ball->body.position.y * CAMERA_RISE / 5 : 0);
    camera_y = camera_fresh ? want : camera_y + (want - camera_y) / 4;
    camera_fresh = false;
    scene.camera.transform.translation.y = camera_y;
    /* A boost opens the view out fast, then eases it back in slowly */
    {
        const int32_t b = demo_course_boost(); // BOOST_TICKS down to 0
        const int32_t t = BOOST_TICKS - b;
        int32_t cut; // percent the focal length is cut by
        if (t < ZOOM_PEAK) {
            /* ease-out: 1 - (1 - t/peak)^2 */
            int32_t r = ZOOM_PEAK - t;
            cut = ZOOM_OUT * (ZOOM_PEAK * ZOOM_PEAK - r * r) /
                  (ZOOM_PEAK * ZOOM_PEAK);
        } else {
            /* smoothstep of b/n, n = ticks left after the peak */
            const int32_t n = BOOST_TICKS - ZOOM_PEAK;
            cut = ZOOM_OUT * (b * b * (3 * n - 2 * b)) / (n * n * n);
        }
        scene.camera.focalLength =
            (FOCAL * S3L_F / (SCREEN_WIDTH / 2)) * (100 - cut) / 100;
    }
    if (ball) {
        place(BALL, ball->body.position);
        models[BALL].transform.rotation.x = (distance_fp * 512L / 1206) % S3L_F;
        models[BALL].transform.rotation.z = -ball->body.position.x / 2;
    }
    CoursePad pads[PAD_VIS];
    uint8_t npads = demo_course_pads(pads, PAD_VIS, -PX_TO_FP(CLIP_BEHIND));
    unsigned tunnels = 0;
    for (unsigned k = 0; k < PAD_VIS; ++k) {
        top_face[k].have = slope_face[k].have = 0;
        pad_info[k].valid = false;
    }
    for (uint8_t i = 0; i < npads; ++i) {
        pad_info[i] = (PadInfo){true, pads[i].half_w < PX_TO_FP(12), pads[i].front_z,
                                pads[i].center.z - pads[i].half_d,
                                pads[i].center.z + pads[i].half_d, 0, 0};
        place(SLAB + i, pads[i].center);
        stretch(SLAB + i, pads[i].roll, pads[i].half_w, pads[i].half_h,
                pads[i].half_d);
        if (pads[i].ramp) {
            place(WEDGE + i, pads[i].ramp_base);
            stretch(WEDGE + i, pads[i].roll, pads[i].ramp_half_w,
                    pads[i].ramp_h, pads[i].ramp_half_d);
        }
        /* a tunnel far ahead is a few pixels: leave it out to save its 16
         * triangles */
        if (pads[i].tunnel && tunnels < TUNNEL_VIS &&
            pads[i].tunnel_base.z - pads[i].tunnel_half_d < PX_TO_FP(110)) {
            place(TUNNEL + tunnels, pads[i].tunnel_base);
            /* the inner walls are at the pad's edges: the mesh is a wall
             * thicker on each side */
            stretch(TUNNEL + tunnels, pads[i].roll, pads[i].half_w * 5 / 4,
                    pads[i].tunnel_h, pads[i].tunnel_half_d);
            ++tunnels;
        }
    }
    /* The nearest COIN_VIS coins get a model */
    int16_t coin_z[COIN_VIS];
    uint8_t coin_obj[COIN_VIS];
    unsigned coins = 0, block = BLOCK;
    for (uint8_t i = 0; i < MAX_OBJECTS; ++i) {
        const PhysicsObject *obj = physics_get_object_by_idx(i);
        if (!obj)
            continue;
        if (obj->object.kind == PICKUP) {
            unsigned at = coins < COIN_VIS ? coins : COIN_VIS;
            while (at > 0 && coin_z[at - 1] > obj->body.position.z)
                --at;
            if (at < COIN_VIS) {
                for (unsigned j = coins < COIN_VIS ? coins : COIN_VIS - 1;
                     j > at; --j) {
                    coin_z[j] = coin_z[j - 1];
                    coin_obj[j] = coin_obj[j - 1];
                }
                coin_z[at] = obj->body.position.z;
                coin_obj[at] = i;
            }
            if (coins < COIN_VIS)
                ++coins;
        }
        if (obj->object.kind == BARRIER && block < MODEL_COUNT) {
            /* What it is is tagged in local_roll. Sliders and static blocks are
             * 7 px cubes standing on the surface, their collider a sphere 3 px
             * above it. A bobber is a spike, as much of it as is out of the
             * surface: it is dangerous once its tip is out. */
            unsigned kind = (unsigned)obj->body.parented.local_roll;
            Vector3 at = obj->body.position;
            bool show = true;
            S3L_Model3D *m = &models[block];
            if (kind == BLOCK_BOB) {
                int32_t ly = obj->body.parented.local_offset.y;
                int32_t tip = PX_TO_FP(3) - ly;
                tip = tip > PX_TO_FP(10) ? PX_TO_FP(10) : tip;
                show = tip > 0;
                at.y = (int16_t)(at.y - ly);
                m->vertices = spike_vertices;
                m->vertexCount = 4;
                m->triangles = spike_faces;
                m->triangleCount = 3;
                m->config.backfaceCulling = 0;
                m->transform.scale.x = m->transform.scale.z = PX_TO_FP(4);
                m->transform.scale.y = tip / 2;
            } else {
                at.y = (int16_t)(at.y - PX_TO_FP(1) / 2);
                m->vertices = slab_vertices;
                m->vertexCount = 8;
                m->triangles = slab_faces;
                m->triangleCount = 12;
                m->config.backfaceCulling = models[SLAB].config.backfaceCulling;
                m->transform.scale.x = m->transform.scale.y = m->transform.scale.z = PX_TO_FP(4);
            }
            if (show) {
                block_kind[block - BLOCK] = (uint8_t)kind;
                place(block, at);
                ++block;
            }
        }
    }
    for (unsigned c = 0; c < coins; ++c) {
        const PhysicsObject *obj = physics_get_object_by_idx(coin_obj[c]);
        place(COIN + c, obj->body.position);
        models[COIN + c].transform.rotation.y =
            S3L_sin(obj->body.position.z / 8) / 10;
        /* the air coins are bigger */
        models[COIN + c].transform.scale.x =
            models[COIN + c].transform.scale.y =
                S3L_F * obj->object.collider.shape.sphere.radius / PX_TO_FP(3);
    }
    S3L_newFrame();

    platform_frame_begin();
    raster_begin();
    S3L_drawScene(scene);
    raster_end(grid_row, overlay_row);
    platform_frame_end();
}

uint8_t core_frame(void) {
    /* Setup */
    PlatformInput in;
    uint16_t now = platform_get_ticks();
    uint16_t elapsed = (uint16_t)(now - s_last_ms); // ms

    /* Timing */
    s_last_ms = now;
    if (elapsed > MAX_FRAME_TIME)
        elapsed = MAX_FRAME_TIME;

    /* Read button edges once per frame. A frame can contain zero or many
     * simulation ticks, so handling pause in game_tick could miss a tap. */
    platform_get_input(&in);
    if (in.buttons & BTN_QUIT)
        return 0;
    uint16_t pressed = (uint16_t)(in.buttons & ~s_prev_buttons);
    s_prev_buttons = in.buttons;
    if ((pressed & BTN_PAUSE) &&
        (game.phase == GAME_RUNNING || game.phase == GAME_PAUSED)) {
        game.phase = game.phase == GAME_RUNNING ? GAME_PAUSED : GAME_RUNNING;
        platform_music_pause(game.phase == GAME_PAUSED);
        requests = 0;
        s_tick_accumulator = 0;
        elapsed = 0;
    }
    if (game.phase != GAME_RUNNING) {
        if (game.phase != GAME_PAUSED &&
            ((pressed & BTN_USE) || (requests & DEMO_RESTART))) {
            start_run();
            platform_music(true);
        }
        requests = 0;
        s_tick_accumulator = 0;
    } else {
        s_tick_accumulator += elapsed;
        while (s_tick_accumulator >= DELTA_TIME) {
            s_tick_accumulator -= DELTA_TIME;
            game_tick(&in);
        }
    }
    render_frame();
    return 1;
}
