#include "audio.h"
#include "collision.h"
#include "fp_math.h"
#include "physics.h"
#include "platform.h"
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

#define S3L_FLAT 0
#define S3L_NEAR_CROSS_STRATEGY 0
#define S3L_PERSPECTIVE_CORRECTION 0 // affine removing per-seg 32b division
#define S3L_SORT 1 // back to front, no z-buffer (8 KB RAM on the PIC)
#define S3L_STENCIL_BUFFER 0
#define S3L_Z_BUFFER 0

#define S3L_MAX_TRIANGES_DRAWN 64 // sort array, 6 B per triangle

#define S3L_PIXEL_FUNCTION draw_pixel

#include "renderer.h"

/* Physics to renderer */

// fp6_t is 64 per px and S3L is S3L_F (512) per unit, so one S3L unit is 8 px
// and the raw values carry over unchanged
#define WORLD_PX_PER_S3L_UNIT (S3L_F / FP_SCALE)

#if !defined(__XC16__)
[[maybe_unused]]
#endif
static S3L_Vec4 vec3_to_s3l(Vector3 v) {
    return (S3L_Vec4){.x = v.x, .y = v.y, .z = v.z, .w = S3L_F};
}

// Binary angle (65536 per turn) to S3L angle (S3L_F per turn)
#if !defined(__XC16__)
[[maybe_unused]]
#endif
static S3L_Unit angle_to_s3l(angle_t a) {
    return (S3L_Unit)(a >> S3L_ANGLE_SHIFT);
}

/* Timing */

#define DELTA_TIME 16u      // ms per physics and input step
#define MAX_FRAME_TIME 200u // max frame time

#define MODEL_COUNT 1

/* Camera */

#define CAMERA_PITCH ((angle_t)(-4096)) // -22.5 deg, looking down
#define CAMERA_YAW_STEP 128u            // 1/512 turn per tick of stick input

static uint16_t s_last_ms;
static uint32_t s_tick_accumulator;
static uint16_t s_prev_buttons;

/* 3D scene */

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
uint16_t l0, l1, l2;
S3L_Vec4 n0, n1, n2, nt;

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
}
#else
void print_physics_obj(const PhysicsObject *p) {
    // TODO: UART
}
#endif

void init_core(void) {
    /* Time */
    s_last_ms = platform_get_ticks();

    //     /* Physics */
    //     physics_init();
    //
    //     /* physics objects */
    //
    //     PhysicsObject player_phys = {
    //         .object = player_obj,
    //         .body = {.position = {0, 0, 0},
    //                  .velocity = {0, 0, 0},
    //                  .roll = 0,
    //                  .omega = 128, // 1/512 turn per tick
    //                  .gravity_enabled = true},
    //     };
    //     PlayerSpawnResult player_result = physics_spawn_player(&player_phys);
    //     player_ref = player_result.ref;
    //
    //     PhysicsObject cube_phys = {
    //         .object = cube_obj,
    //         .body = {.position = {0, -1024, 0},
    //                  .velocity = {0, 0, 0},
    //                  .roll = 0,
    //                  .omega = 0,
    //                  .gravity_enabled = false},
    //     };
    //     ObjectSpawnResult cube_result = physics_spawn_object(&cube_phys);
    //     cube_ref = cube_result.ref;
    //
    //     // Make the world scroll and not the player
    //     physics_set_scroll_speed(8);

    /* Camera & rendering */

    // teleportPoint.x = 6 * S3L_F;
    // teleportPoint.y = -3 * S3L_F;
    // teleportPoint.z = 3 * S3L_F / 2;
    // teleportPoint.w = S3L_F;

    // TODO: Setup timing

    // S3L_model3DInit(cubeVertices, S3L_CUBE_VERTEX_COUNT, cubeTriangles,
    //                 S3L_CUBE_TRIANGLE_COUNT, &cubeModel);

    S3L_model3DInit(sphere_vertices, S3L_ICOSPHERE_VERTEX_COUNT,
                    sphere_triangles, S3L_ICOSPHERE_TRIANGLE_COUNT,
                    &sphere_model);

    // S3L_model3DInit(cube_vertices, S3L_CUBE_VERTEX_COUNT, cube_triangles,
    //                 S3L_CUBE_TRIANGLE_COUNT, &cube_model);

    models[0] = sphere_model;
    // models[1] = cube_model;

    toLight.x = 10;
    toLight.y = 10;
    toLight.z = 10;

    S3L_vec3Normalize(&toLight);

    S3L_sceneInit(models, MODEL_COUNT, &scene);

    // shift the camera a little bit backwards
    scene.camera.transform.translation.z = c_z;
    // scene.camera.transform.rotation.x = angle_to_s3l(CAMERA_PITCH);
    // scene.camera.focalLength = 400;

    // shift the cube a little bit downwards
    // scene.models[1].transform.translation.y = -2 * S3L_F;
}

static void game_tick(const PlatformInput *in) {
    /* Physics */
    // tick_physics();

    // Is a const player, (non-mutable), thanks Rust-isms!
    // const PhysicsObject p = *physics_get_player_by_ref(player_ref);

    // Death
    // if (p.body.position.y < -8 * S3L_F) {
    //     exit(0);
    // }
    //
    //     // Copy physics to rendering
    //     scene.models[0].transform.translation = vec3_to_s3l(p.body.position);
    //     scene.models[0].transform.rotation.x = angle_to_s3l(p.body.roll);

    // print_physics_obj(&p);

    //     const PhysicsObject o = *physics_get_object_by_ref(cube_ref);
    //     scene.models[1].transform.translation.z = o.body.position.z;
    //     print_physics_obj(&o);
    //
    //     bool is_hitting = physics_is_player_hitting(player_ref, cube_ref);
    //     if (is_hitting) {
    //         printf("hitting: %d \n", is_hitting);
    //     }

    /* Input */
    uint16_t pressed = (uint16_t)(in->buttons & ~s_prev_buttons);

    if (pressed & BTN_JUMP)
        sound_play(SFX_GROUND);
    if (pressed & BTN_USE)
        sound_play(SFX_LOSE);

    // TODO: simplistic camera controller does not take into account camera
    // rotation, so always moves along x, y rails rather than relative to camera
    if (in->l_stick_x > 600) {
        // right
        c_x += 10;
    } else if (in->l_stick_x < 400) {
        c_x -= 10;
    }

    if (in->l_stick_y > 600) {
        // up
        c_z += 10;
    } else if (in->l_stick_y < 400) {
        c_z -= 10;
    }
    //
    //     if (in->r_stick_x > 600) {
    //         // right
    //         camera_yaw -= CAMERA_YAW_STEP;
    //     } else if (in->r_stick_x < 400) {
    //         camera_yaw += CAMERA_YAW_STEP;
    //     }

    // if (in->r_stick_y > 600) {
    //     // up
    //     up_down += 10;
    // } else if (in->r_stick_y < 400) {
    //     up_down -= 10;
    // }

    // player input works, collisions get a little funny at the edges
    // TODO: Really it should be in X to go left/right
    // if (in->r_stick_y > 600) {
    //     // fwd
    //     Vector3 input = {.x = 4, .y = 0, .z = 0};
    //     physics_apply_player_input(player_ref, input);
    // } else if (in->r_stick_y < 400) {
    //     Vector3 input = {.x = -4, .y = 0, .z = 0};
    //     physics_apply_player_input(player_ref, input);
    // }
    //
    //     scene.camera.transform.rotation.y = angle_to_s3l(camera_yaw);
    //     scene.camera.transform.translation.y = up_down;
    //     scene.camera.transform.translation.x = c_x;
    //     scene.camera.transform.translation.z = c_z;
    // scene.camera.transform.translation.y = c_y;

    // camera orbit is too hard
    // S3L_Unit c_sin = S3L_sin(around);
    // S3L_Unit c_cos = S3L_cos(around);
    // scene.camera.transform.translation.x = c_sin;
    // scene.camera.transform.translation.z = -S3L_F + 2 * c_cos;
    // scene.camera.transform.rotation.y = around;

    s_prev_buttons = in->buttons;
}

/*
 * Draw a single S3L rendered pixel to the screen
 * TODO: For the real PIC implementation of this it seems far from optimal to
 * call a function every time a pixel is ready! Rather, turn this into a macro
 * or inline it somehow to remove the overhead?
 */
static void draw_pixel(S3L_PixelInfo *p) {
    uint8_t r, g, b;

    r = 190;
    g = 81;
    b = 195;

#if !defined(__XC16__)
    int16_t f;
    int16_t l;

    switch (p->modelIndex) {
    case 0:
        if (p->barycentric[0] != 0 && p->barycentric[1] != 0 &&
            p->barycentric[2] != 0)
            return;

        S3L_getIndexedTriangleValues(p->triangleIndex, sphere_model.triangles,
                                     sphere_normals, 3, &n0, &n1, &n2);

        l0 = 256 + S3L_clamp(S3L_vec3Dot(n0, toLight), -511, 511) / 2;
        l1 = 256 + S3L_clamp(S3L_vec3Dot(n1, toLight), -511, 511) / 2;
        l2 = 256 + S3L_clamp(S3L_vec3Dot(n2, toLight), -511, 511) / 2;

        l = S3L_interpolateBarycentric(l0, l1, l2, p->barycentric);
        // int16_t l = S3L_interpolateBarycentric(48, 40, 102, p->barycentric);

        // S3L_Unit fog = 0;
        // r = S3L_clamp(((S3L_Unit)r * l) - fog, 0, 255);
        // g = S3L_clamp(((S3L_Unit)g * l) - fog, 0, 255);
        // b = S3L_clamp(((S3L_Unit)b * l) - fog, 0, 255);

        // r = S3L_clamp((((int16_t)r) * l) / S3L_F, 0, 255);
        // g = S3L_clamp((((int16_t)g) * l) / S3L_F, 0, 255);
        // b = S3L_clamp((((int16_t)b) * l) / S3L_F, 0, 255);

        f = ((p->depth - S3L_NEAR) * 255) / (S3L_F * 64);

        f = f << 1;
        //
        //     r = S3L_clamp(((int16_t)r) + f, 0, 255);
        //     g = S3L_clamp(((int16_t)g) + f, 0, 255);
        //     b = S3L_clamp(((int16_t)b) + f, 0, 255);

        r = S3L_clamp((((int16_t)r) * l) / S3L_F + f, 0, 255);
        g = S3L_clamp((((int16_t)g) * l) / S3L_F + f, 0, 255);
        b = S3L_clamp((((int16_t)b) * l) / S3L_F + f, 0, 255);
        break;
    case 1:
        if (p->triangleIndex == 0 || p->triangleIndex == 1 ||
            p->triangleIndex == 4 || p->triangleIndex == 5) {
            // brightest
            r += 50;
            g += 50;
            b += 50;
        } else if (p->triangleIndex == 2 || p->triangleIndex == 3 ||
                   p->triangleIndex == 6 || p->triangleIndex == 7) {
            // middle
            r += 25;
            g += 25;
            b += 25;
        } else {
            // dimmest
            r += 10;
            g += 10;
            b += 10;
        }
        //         if (p->barycentric[0] != 0 && p->barycentric[1] != 0 &&
        //             p->barycentric[2] != 0) {
        //             r += 50;
        //             g += 50;
        //             b += 50;
        //         }
        //
        //         S3L_getIndexedTriangleValues(p->triangleIndex,
        //         cube_model.triangles,
        //                                      cube_normals, 3, &n0, &n1, &n2);
        //
        //         l0 = 256 + S3L_clamp(S3L_vec3Dot(n0, toLight), -511, 511) /
        //         2; l1 = 256 + S3L_clamp(S3L_vec3Dot(n1, toLight), -511, 511)
        //         / 2; l2 = 256 + S3L_clamp(S3L_vec3Dot(n2, toLight), -511,
        //         511) / 2;
        //
        //         int16_t f = ((p->depth - S3L_NEAR) * 255) / (S3L_F * 64);
        //
        //         l = S3L_interpolateBarycentric(l0, l1, l2, p->barycentric);
        //
        //         f = f << 1;
        //
        //         r = S3L_clamp((((int16_t)r) * l) / S3L_F + f, 0, 255);
        //         g = S3L_clamp((((int16_t)g) * l) / S3L_F + f, 0, 255);
        //         b = S3L_clamp((((int16_t)b) * l) / S3L_F + f, 0, 255);

        break;
    }
#else
    if (p->barycentric[0] != 0 && p->barycentric[1] != 0 &&
        p->barycentric[2] != 0)
        return;
#endif

    platform_set_pixel(p->x, p->y, r, g, b);
}

static void render_frame(void) {

    scene.models[0].transform.rotation.y += 10;
    scene.models[0].transform.rotation.x += 4;

    // scene.models[1].transform.rotation.y += 10;
    // scene.models[1].transform.rotation.x += 4;

    S3L_newFrame();

    platform_clear_screen();

    S3L_drawScene(scene);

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
    platform_frame_end();
}

uint8_t pos = 0;

uint8_t core_frame(void) {
    /* Setup */
    PlatformInput in;
    uint16_t now = platform_get_ticks();
    uint16_t elapsed = (uint16_t)(now - s_last_ms); // ms

    /* Timing */
    s_last_ms = now;
    if (elapsed > MAX_FRAME_TIME)
        elapsed = MAX_FRAME_TIME;

    s_tick_accumulator += (uint32_t)elapsed;
    // printf("elapsed: %d, ", elapsed);
    // printf("s_tick_acc: %d\n", s_tick_accumulator);

    /* Input */
    platform_get_input(&in);
    if (in.buttons & BTN_QUIT)
        return 0;

    while (s_tick_accumulator >= DELTA_TIME) {
        s_tick_accumulator -= DELTA_TIME;
        game_tick(&in);
    }

    /* Rendering */
    render_frame();

    // now move and rotate the cube a little to see some movement:

    // scene.camera.transform.rotation.x += 10;
    // scene.camera.transform.rotation.z += 10;

    // scene.models[0].transform.translation.x = S3L_sin(++pos * 2 + 1) + 1;
    // scene.models[0].transform.translation.y = S3L_sin(pos * 2) + 1;
    // scene.models[0].transform.translation.x = S3L_cos(++pos * 2);
    // scene.models[0].transform.translation.y = 8 * S3L_sin(pos * 2) + 512;
    // scene.models[0].transform.translation.z = 2 * S3L_cos(pos * 6);
    // 2;

    return 1; /* continue */
}
