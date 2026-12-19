#ifndef DEMO_COURSE_H
#define DEMO_COURSE_H
#include "game_physics.h"
/* SDL key-down requests wait for the next 16 ms simulation tick. */
typedef enum { DEMO_COIN = 1, DEMO_DEATH = 2, DEMO_LEVEL = 4, DEMO_RESTART = 8 } DemoAction;
void demo_request(DemoAction action);
const GameState *demo_state(void);
bool demo_start(PlayerRef *player);
bool demo_prepare(PlayerRef player, int16_t steering);
/* True once the ball has been shoved back off z = 0 by the front of a platform. */
bool demo_crashed(PlayerRef player);
/* HUD for raster_end(): draws row y of the overlay into line */
void demo_overlay_row(const GameState *game, uint8_t y, uint16_t *line);
/* Red GAME OVER text for the death screen, drawn after any color filter */
void demo_game_over_row(uint8_t y, uint16_t *line);

/* What a block (a BARRIER object) does. Tagged in its body.parented.local_roll. */
enum { BLOCK_SLIDE, BLOCK_BOB, BLOCK_STATIC };

/* A platform as the renderer sees it, in physics axes (y down). */
typedef struct {
    fp6_t front_z;                 /* the platform's real front edge, which the slab is cut from */
    Vector3 center;                /* middle of the slab */
    fp6_t half_w, half_h, half_d;  /* slab half extents */
    angle_t roll;                  /* about z, same as RigidBody.roll. Changes on rotating platforms */
    bool ramp;                     /* a wedge sits on the far end of the top, in one lane */
    Vector3 ramp_base;             /* middle of the wedge's base, on the top surface */
    fp6_t ramp_h, ramp_half_w, ramp_half_d; /* wedge height, half width, half length */
    bool tunnel;                   /* a canopy over part of the top */
    Vector3 tunnel_base;           /* its middle, on the top surface at the centre line */
    fp6_t tunnel_h, tunnel_half_d; /* height above the top, half length */
} CoursePad;

/* Platforms in front of z_clip, nearest first. A platform is cut at z_clip, so
 * nothing the renderer draws crosses the camera's near plane. */
uint8_t demo_course_pads(CoursePad *out, uint8_t max, fp6_t z_clip);
/* Test hooks. Seed the next demo_start (otherwise it mixes in the clock). */
void demo_course_seed(uint16_t seed);
/* Pads planned without proof the ball can reach them, since demo_start */
uint16_t demo_course_fallbacks(void);
/* Ticks left of the lift-off boost, for effects (30 down to 0) */
uint8_t demo_course_boost(void);
/* The ball is inside a tunnel (between its walls) */
bool demo_course_in_tunnel(void);
#endif
