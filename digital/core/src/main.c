#include "audio.h"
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
#define PAD_VIS 4
#define COIN_VIS 6
#define TUNNEL_VIS 2
#define BLOCK_VIS 3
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
static uint16_t distance_fp;
static int32_t camera_y; // smoothed camera height, S3L units
static bool camera_fresh;
static PlayerRef player_ref;

static void start_run(void) {
    requests = 0;
    distance_fp = 0;
    camera_fresh = true;
    game_reset(&game);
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
            return rgb(70, 235, 200); // top
        case 0:
            return rgb(30, 130, 150); // near end
        default:
            return rgb(24, 84, 122); // sides
        }
    }
    if (model < TUNNEL) /* slope is lit, sides are not */
        return tri >= 2 && tri < 4 ? rgb(255, 84, 160) : rgb(176, 40, 110);
    if (model < BLOCK) /* canopy: roof, ring, outer walls, inner walls */
        return tri < 2    ? rgb(170, 140, 255)
               : tri < 8  ? rgb(120, 90, 220)
               : tri < 12 ? rgb(88, 62, 180)
                          : rgb(44, 30, 96);
    switch (tri /
            2u) { /* red blocks: top light, near face bright, sides dark */
    case 4:
        return rgb(255, 138, 105);
    case 0:
        return rgb(255, 49, 74);
    default:
        return rgb(153, 26, 64);
    }
}

/* S3L depth to the raster's 16 bits, far depths saturate */
static uint16_t depth_to_u16(S3L_Unit z) {
    return z > 0xFFFF ? 0xFFFFu : (uint16_t)z;
}

/*
 * S3L_TRIANGLE_FUNCTION: receives every visible projected triangle from
 * S3L_drawScene(). x and y are already screen pixels (S3L_ScreenCoord, 16 bit)
 * and z is clamped to S3L_NEAR or farther.
 */
static inline void emit_triangle(S3L_Vec4 p0, S3L_Vec4 p1, S3L_Vec4 p2,
                                 S3L_Index model, S3L_Index tri) {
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

/* Raster overlay: HUD over the models */
static void overlay_row(uint8_t y, uint16_t *line) {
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
    for (uint8_t i = 0; i < npads; ++i) {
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
            /* A block 7 px wide standing on the surface. Its collider is a
             * sphere 3 px above it. */
            Vector3 at = obj->body.position;
            at.y = (int16_t)(at.y - PX_TO_FP(1) / 2);
            place(block, at);
            models[block].transform.scale.x = models[block].transform.scale.z =
                PX_TO_FP(4);
            models[block].transform.scale.y = PX_TO_FP(4);
            ++block;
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
