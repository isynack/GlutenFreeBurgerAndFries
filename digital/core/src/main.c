#include "audio.h"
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
#define PITCH 32
#define FOCAL 100
#define CAMERA_HEIGHT 19
#define CAMERA_BACK 22
#define ROAD_HALF 24

static GameState game;
static unsigned requests;

void demo_request(DemoAction action) { requests |= (unsigned)action; }
const GameState *demo_state(void) { return &game; }
static uint16_t s_last_ms;
static uint32_t s_tick_accumulator;
static uint16_t s_prev_buttons;

/* Positions use the same 64 units per world pixel as the physics engine.
 * The demo spawns one target at a time. Keep the other mesh hidden. */
enum { BALL, COIN, BARRIER_MODEL, MODEL_COUNT };
static S3L_Scene scene;
static S3L_Model3D models[MODEL_COUNT];
static const S3L_Unit ball_vertices[] = {ICOSPHERE_VERTICES(384L)};
static const S3L_Index ball_faces[] = {ICOSPHERE_TRIANGLES};
static const S3L_Unit box_vertices[] = {S3L_CUBE_VERTICES(384L)};
static const S3L_Index box_faces[] = {S3L_CUBE_TRIANGLES};
#define RING(z)                                                                \
    192, 0, z, 136, 136, z, 0, 192, z, -136, 136, z, -192, 0, z, -136, -136,   \
        z, 0, -192, z, 136, -136, z
static const S3L_Unit coin_vertices[] = {RING(-38), RING(38)};
#define EDGE(i, j) i, j, j + 8, i, j + 8, i + 8
static const S3L_Index coin_faces[] = {
    0,          1,          2,          0,          2,          3,
    0,          3,          4,          0,          4,          5,
    0,          5,          6,          0,          6,          7,
    8,          10,         9,          8,          11,         10,
    8,          12,         11,         8,          13,         12,
    8,          14,         13,         8,          15,         14,
    EDGE(0, 1), EDGE(1, 2), EDGE(2, 3), EDGE(3, 4), EDGE(4, 5), EDGE(5, 6),
    EDGE(6, 7), EDGE(7, 0)};
static uint16_t distance_fp;
static PlayerRef player_ref;

S3L_Scene scene;

// S3L_Vec4 teleportPoint;

uint32_t frame = 0;
uint32_t previousTriangle = 1000;

// we'll use a predefined geometry of a cube from the library:

// S3L_Unit cubeVertices[] = {S3L_CUBE_VERTICES(S3L_F)};
// S3L_Index cubeTriangles[] = {S3L_CUBE_TRIANGLES};
//
// S3L_Model3D cubeModel; // 3D model, has a geometry, position, rotation etc.

S3L_Unit sphere_vertices[] = {ICOSPHERE_VERTICES(S3L_F)};
S3L_Index sphere_triangles[] = {ICOSPHERE_TRIANGLES};
S3L_Unit sphere_normals[] = {ICOSPHERE_NORMALS};
// S3L_Unit sphere_vertices[] = {S3L_CUBE_VERTICES(S3L_F / 2)};
// S3L_Index sphere_triangles[] = {S3L_CUBE_TRIANGLES};
// S3L_Unit sphere_normals[] = {CUBE_NORMALS};

S3L_Model3D sphere_model;

// S3L_Unit cube_vertices[] = {S3L_CUBE_VERTICES(2 * S3L_F)};
// S3L_Index cube_triangles[] = {S3L_CUBE_TRIANGLES};
// S3L_Unit cube_normals[] = {CUBE_NORMALS};
//
// S3L_Model3D cube_model;

S3L_Model3D models[MODEL_COUNT];

S3L_Vec4 toLight;

// const Object player_obj = {
//     .state = ACTIVE,
//     .collider = {.type = SPHERE, .shape.sphere = {256}},
// };
//
// const Object cube_obj = {
//     .state = ACTIVE,
//     .collider = {.type = RECTANGLE,
//                  .shape.rectangle =
//                      {
//                          .half_w = 512,
//                          .half_h = 512,
//                          .half_d = 512,
//                      }},
// };
//
// PlayerRef player_ref;
// PlayerRef cube_ref;

int16_t c_x = 0;
int16_t c_z = -1 * S3L_F;
angle_t camera_yaw = 0;
int16_t up_down = 0;

#if !defined(__XC16__)
void print_physics_obj(const PhysicsObject *p) {
    printf("x: %d, y: %d, z: %d, vx: %d, vy: %d, vz: %d, roll: %d, omega: %d\n",
           p->body.position.x, p->body.position.y, p->body.position.z,
           p->body.velocity.x, p->body.velocity.y, p->body.velocity.z,
           p->body.roll, p->body.omega);
    static void start_run(void) {
        requests = 0;
        distance_fp = 0;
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
        S3L_model3DInit(coin_vertices, 16, coin_faces, 28, &models[COIN]);
        S3L_model3DInit(box_vertices, 8, box_faces, 12, &models[BARRIER_MODEL]);
        S3L_sceneInit(models, MODEL_COUNT, &scene);
        scene.camera.focalLength = FOCAL * S3L_F / (SCREEN_WIDTH / 2);
        scene.camera.transform.translation.y = PX_TO_FP(CAMERA_HEIGHT - 3);
        scene.camera.transform.translation.z = -PX_TO_FP(CAMERA_BACK);
        scene.camera.transform.rotation.x = -PITCH;
    }

    static void game_tick(const PlatformInput *in) {
        unsigned actions = requests;
        requests = 0;
        if (game.phase != GAME_RUNNING)
            return;
        int16_t steering =
            in->l_stick_x < 384u ? -32 : (in->l_stick_x > 640u ? 32 : 0);
        if (!demo_prepare(player_ref, steering)) {
            game.phase = GAME_ERROR;
            physics_set_scroll_speed(0);
            return;
        }
        distance_fp = (uint16_t)(distance_fp + (uint16_t)game.progress.speed);
        tick_physics();
        if (actions & DEMO_LEVEL)
            game.progress.ticks = LEVEL_TICKS - 1u;
        GameCue cue = game_after_physics_with_events(
            &game, player_ref, PX_TO_FP(16), (actions & DEMO_COIN) != 0,
            (actions & DEMO_DEATH) != 0);
        if (cue != CUE_NONE)
            platform_play_cue(cue);
    }
    static void draw_pixel(S3L_PixelInfo * p) {
        if (p->modelIndex == BALL) {
            /* Alternating facets make rotation readable at this resolution. */
            uint8_t shade = (uint8_t)(p->triangleIndex % 5);
            if (shade == 0)
                platform_set_pixel(p->x, p->y, 222, 255, 255);
            else
                platform_set_pixel(p->x, p->y, 30, (uint8_t)(80 + shade * 36),
                                   250);
        } else if (p->modelIndex == COIN) {
            if (p->triangleIndex >= 12)
                platform_set_pixel(p->x, p->y, 221, 108, 12);
            else
                platform_set_pixel(p->x, p->y, 255, 218, 52);
        } else {
            unsigned face = p->triangleIndex / 2u;
            if (face == 4)
                platform_set_pixel(p->x, p->y, 255, 138, 105);
            else if (face == 0)
                platform_set_pixel(p->x, p->y, 255, 49, 74);
            else
                platform_set_pixel(p->x, p->y, 153, 26, 64);
        }
    }

    /*
     * Flat color of one triangle.
     * Sphere: brightness from the averaged vertex normals against toLight,
     * 1 (facing away) to 511 (facing the light) out of 512.
     */
    static uint16_t shade(S3L_Index model, S3L_Index tri) {
        S3L_Vec4 n0, n1, n2;
        S3L_Unit l;
        uint8_t r = 190, g = 81, b = 195;

        if (model == 0) {
            S3L_getIndexedTriangleValues(tri, sphere_model.triangles,
                                         sphere_normals, 3, &n0, &n1, &n2);
            n0.x += n1.x + n2.x;
            n0.y += n1.y + n2.y;
            n0.z += n1.z + n2.z;

            l = 256 + S3L_clamp(S3L_vec3Dot(n0, toLight) / 3, -510, 510) / 2;
            r = (uint8_t)(r * l / S3L_F);
            g = (uint8_t)(g * l / S3L_F);
            b = (uint8_t)(b * l / S3L_F);
        }

        return rgb888_to_rgb_565(r, g, b);
        /* Intersect each screen row with the floor plane using the scene
         * camera. Draw the road first so its long triangles never obscure a
         * near pickup in the PIC's depth-sorted renderer. */
        static void draw_road(const PhysicsObject *ball) {
            const int32_t sn = S3L_sin(PITCH), cs = S3L_cos(PITCH);
            const int center = (int)SCREEN_WIDTH / 2;
            for (uint16_t y = 0; y < SCREEN_HEIGHT; ++y) {
                int dy = (int)y - (int)SCREEN_HEIGHT / 2;
                int32_t ray = sn * FOCAL + cs * dy;
                int width = 0, stripe = 0, shadow = -200;
                if (ray > 0) {
                    width = (int)(ROAD_HALF * ray / (CAMERA_HEIGHT * S3L_F));
                    if (width > 0) {
                        int32_t z = CAMERA_HEIGHT * (cs * FOCAL - sn * dy) *
                                    FP_SCALE / ray;
                        if (ball && abs((int)(z / FP_SCALE) - CAMERA_BACK) <= 2)
                            shadow =
                                center + (int)((int32_t)ball->body.position.x *
                                               width / (ROAD_HALF * FP_SCALE));
                        stripe = (int)(((z + distance_fp) / FP_SCALE) % 16);
                    }
                }
                int edge = width / 14 + 1;
                for (uint16_t x = 0; x < SCREEN_WIDTH; ++x) {
                    int dx = abs((int)x - center);
                    if (dx >= width) {
                        if (y < 24) {
                            platform_set_pixel(x, y, (uint8_t)(24 + y * 4), 27,
                                               (uint8_t)(64 + y * 3));
                        } else if (y < 43) {
                            int ridge = abs((int)((x + 4u) % 32u) - 16);
                            if ((int)y < 24 + ridge / 2)
                                platform_set_pixel(x, y, 255, 124, 108);
                            else
                                platform_set_pixel(x, y, (uint8_t)(102 - y), 35,
                                                   97);
                        } else
                            platform_set_pixel(x, y, 19, 18, 46);
                    } else if (abs((int)x - shadow) <= width / 8) {
                        platform_set_pixel(x, y, 16, 22, 48);
                    } else if (dx >= width - edge) {
                        if (stripe < 8)
                            platform_set_pixel(x, y, 255, 85, 137);
                        else
                            platform_set_pixel(x, y, 255, 197, 148);
                    } else if (stripe == 0 || dx == width / 2) {
                        platform_set_pixel(x, y, 68, 104, 152);
                    } else {
                        platform_set_pixel(x, y, 36, 49, 85);
                    }
                }
            }
        }

        static void place(unsigned index, const PhysicsObject *obj) {
            Vector3 v = obj->body.position;
            models[index].config.visible = 1;
            models[index].transform.translation.x = v.x;
            models[index].transform.translation.y = -(int32_t)v.y;
            models[index].transform.translation.z = v.z;
        }

        /* S3L depth to the raster's 16 bits, far depths saturate */
        static uint16_t depth_to_u16(S3L_Unit z) {
            return z > 0xFFFF ? 0xFFFFu : (uint16_t)z;
        }

        /*
         * S3L_TRIANGLE_FUNCTION uses every visible projected triangle from
         * S3L_drawScene(). x and y are already screen pixels (S3L_ScreenCoord,
         * 16 bit) and z is clamped to S3L_NEAR or farther.
         */
        static inline void emit_triangle(S3L_Vec4 p0, S3L_Vec4 p1, S3L_Vec4 p2,
                                         S3L_Index model, S3L_Index tri) {
            RasterTri t = {
                .x = {(int16_t)p0.x, (int16_t)p1.x, (int16_t)p2.x},
                .y = {(int16_t)p0.y, (int16_t)p1.y, (int16_t)p2.y},
                .z = {depth_to_u16(p0.z), depth_to_u16(p1.z),
                      depth_to_u16(p2.z)},
                .color = shade(model, tri),
            };
            raster_add(&t);
        }

        /*
         * S3L_PIXEL_FUNCTION: required by renderer.h for S3L_drawTriangle(),
         * which is still compiled but never called. Drawing goes through
         * emit_triangle().
         */
        static void draw_pixel(S3L_PixelInfo * p) { (void)p; }

        static void render_frame(void) {
            const PhysicsObject *ball = physics_get_player_by_ref(player_ref);
            for (unsigned i = 0; i < MODEL_COUNT; ++i)
                models[i].config.visible = 0;
            if (ball) {
                place(BALL, ball);
                models[BALL].transform.rotation.x =
                    (distance_fp * 512L / 1206) % S3L_F;
                models[BALL].transform.rotation.z = -ball->body.position.x / 2;
            }
            for (uint8_t i = 0; i < MAX_OBJECTS; ++i) {
                const PhysicsObject *obj = physics_get_object_by_idx(i);
                if (!obj)
                    continue;
                if (obj->object.kind == PICKUP)
                    place(COIN, obj);
                if (obj->object.kind == BARRIER)
                    place(BARRIER_MODEL, obj);
            }
            models[COIN].transform.rotation.y = (distance_fp / 8u) % S3L_F;
            S3L_newFrame();

            platform_frame_begin();
            raster_begin();

            S3L_drawScene(scene);

            raster_end();

            //     static uint16_t column[SCREEN_HEIGHT];
            //     uint8_t x, y;
            //
            //     platform_frame_begin();
            //     for (x = 0; x < SCREEN_WIDTH; x++) {
            //         // uint8_t shade = (uint8_t)(x & 0x1Fu); /* 5-bit red */
            //         for (y = 0; y < SCREEN_HEIGHT; y++) {
            //             column[y] = (uint16_t)(0xFF);
            //         }
            //         platform_draw_column(x, 0, SCREEN_HEIGHT, column);
            //     }
            /* The runway fills every pixel. Avoid a redundant full LCD clear.
             */
#ifdef __XC16__
            platform_frame_begin();
#else
            platform_clear_screen();
#endif
            draw_road(ball);
            S3L_drawScene(scene);
            demo_overlay(&game);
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

            /* Read button edges once per frame. A frame can contain zero or
             * many simulation ticks, so handling pause in game_tick could miss
             * a tap. */
            platform_get_input(&in);
            if (in.buttons & BTN_QUIT)
                return 0;
            uint16_t pressed = (uint16_t)(in.buttons & ~s_prev_buttons);
            s_prev_buttons = in.buttons;
            if ((pressed & BTN_PAUSE) &&
                (game.phase == GAME_RUNNING || game.phase == GAME_PAUSED)) {
                game.phase =
                    game.phase == GAME_RUNNING ? GAME_PAUSED : GAME_RUNNING;
                requests = 0;
                s_tick_accumulator = 0;
                elapsed = 0;
            }
            if (game.phase != GAME_RUNNING) {
                if (game.phase != GAME_PAUSED &&
                    ((pressed & BTN_USE) || (requests & DEMO_RESTART)))
                    start_run();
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
