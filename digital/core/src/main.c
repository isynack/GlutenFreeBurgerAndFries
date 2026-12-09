#include "audio.h"
#include "physics.h"
#include "platform.h"
#include <stdint.h>
#include <sys/types.h>

/* setup the renderer */

#define TEXTURES 1 // whether to use textures for the level
#define FOG 1

#define S3L_RESOLUTION_X SCREEN_WIDTH
#define S3L_RESOLUTION_Y SCREEN_HEIGHT

#define S3L_NEAR (S3L_F / 5)

#define S3L_USE_WIDER_TYPES 0

#define S3L_FLAT 0
#define S3L_NEAR_CROSS_STRATEGY 0
#define S3L_PERSPECTIVE_CORRECTION 2
#define S3L_SORT 0
#define S3L_STENCIL_BUFFER 0
#define S3L_Z_BUFFER 1

#define S3L_MAX_TRIANGES_DRAWN 512

#define S3L_PIXEL_FUNCTION draw_pixel

#include "renderer.h"

/* Timing */

#define TICRATE 35u   // game tick rate
#define STALLOUT 200u // skip time after stallout

static uint16_t s_last_ms;
static uint32_t s_tic_acc;
static uint16_t s_prev_buttons;

/* 3D scene */

S3L_Scene scene;

S3L_Vec4 teleportPoint;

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

S3L_Model3D model; // 3D model, has a geometry, position, rotation etc.

S3L_Vec4 toLight;
uint16_t l0, l1, l2;
S3L_Vec4 n0, n1, n2, nt;

void core_init(void) {
    s_last_ms = platform_get_ticks();

    teleportPoint.x = 6 * S3L_F;
    teleportPoint.y = -3 * S3L_F;
    teleportPoint.z = 3 * S3L_F / 2;
    teleportPoint.w = S3L_F;

    // TODO: Setup timing

    // S3L_model3DInit(cubeVertices, S3L_CUBE_VERTEX_COUNT, cubeTriangles,
    //                 S3L_CUBE_TRIANGLE_COUNT, &cubeModel);

    S3L_model3DInit(sphere_vertices, S3L_ICOSPHERE_VERTEX_COUNT,
                    sphere_triangles, S3L_ICOSPHERE_TRIANGLE_COUNT, &model);

    toLight.x = 1;
    toLight.y = 1;
    toLight.z = 1;

    S3L_vec3Normalize(&toLight);

    S3L_sceneInit(&model, 1, &scene);

    // shift the camera a little bit backwards so that it's not inside the cube:
    scene.camera.transform.translation.z = -2 * S3L_F;
}

static void game_tic(const PlatformInput *in) {
    uint16_t pressed = (uint16_t)(in->buttons & ~s_prev_buttons);

    if (pressed & BTN_FIRE)
        sound_play(SFX_GROUND);
    if (pressed & BTN_USE)
        sound_play(SFX_LOSE);

    s_prev_buttons = in->buttons;
}

static void draw_pixel(S3L_PixelInfo *p) {
    uint8_t r, g, b;

    r = 190;
    g = 81;
    b = 195;

    // r = S3L_min(p->triangleIndex, 255);
    // g = r;
    // b = r;

    S3L_getIndexedTriangleValues(p->triangleIndex, model.triangles,
                                 sphere_normals, 3, &n0, &n1, &n2);

    l0 = 256 + S3L_clamp(S3L_vec3Dot(n0, toLight), -511, 511) / 2;
    l1 = 256 + S3L_clamp(S3L_vec3Dot(n1, toLight), -511, 511) / 2;
    l2 = 256 + S3L_clamp(S3L_vec3Dot(n2, toLight), -511, 511) / 2;

    int16_t l = S3L_interpolateBarycentric(l0, l1, l2, p->barycentric);
    // int16_t l = S3L_interpolateBarycentric(48, 40, 102, p->barycentric);

    // S3L_Unit fog = 0;
    // r = S3L_clamp(((S3L_Unit)r * l) - fog, 0, 255);
    // g = S3L_clamp(((S3L_Unit)g * l) - fog, 0, 255);
    // b = S3L_clamp(((S3L_Unit)b * l) - fog, 0, 255);

    r = S3L_clamp((((int16_t)r) * l) / S3L_F, 0, 255);
    g = S3L_clamp((((int16_t)g) * l) / S3L_F, 0, 255);
    b = S3L_clamp((((int16_t)b) * l) / S3L_F, 0, 255);

    platform_set_pixel(p->x, p->y, r, g, b);
}

static void render_frame(void) {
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

uint8_t core_frame(void) {
    /* Setup */
    PlatformInput in;
    uint16_t now = platform_get_ticks();
    uint16_t elapsed = (uint16_t)(now - s_last_ms);

    /* Timing */
    s_last_ms = now;
    if (elapsed > STALLOUT)
        elapsed = STALLOUT;

    s_tic_acc += (uint32_t)elapsed * TICRATE;

    /* Input */
    platform_get_input(&in);
    if (in.buttons & BTN_QUIT)
        return 0;

    while (s_tic_acc >= 100u) {
        s_tic_acc -= 1000u;
        game_tic(&in);
    }

    /* Rendering */
    render_frame();

    // now move and rotate the cube a little to see some movement:
    scene.models[0].transform.rotation.y += 10;
    scene.models[0].transform.rotation.x += 4;
    // scene.models[0].transform.translation.x = S3L_sin((elapsed % 200) * 4);
    // scene.models[0].transform.translation.y = S3L_sin((elapsed % 200) * 2) /
    // 2;

    return 1; /* continue */
}
