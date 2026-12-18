/* Falling ball onto one rolled tile (the tile row passes under the ball): does it get caught?
 * Sweep tile size, roll, lateral position (incl. near the edge), fall speed, z offset in tile. */
#include "physics.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#define HALF_W 15
static int caught(int half_d, int half_h, double roll_deg, double bx, double vfall_px, double zoff, double *maxpen) {
    physics_init();
    angle_t roll = (angle_t)(int16_t)lround(roll_deg / 360.0 * 65536.0);
    double th = roll_deg * M_PI / 180.0;
    /* top surface centre line at y=10, x=0; tile centre = top - R(0,-hh) */
    double cx = 0 - half_h * sin(th), cy = 10 + half_h * cos(th);
    double surf_at_bx = 10 + bx * tan(th);
    PhysicsObject ball = {.object = {.state = ACTIVE, .collider = {.type = SPHERE, .shape.sphere = {PX_TO_FP(3)}}},
        .body = {.gravity_enabled = true, .position = {(int16_t)lround(bx * 64), (int16_t)lround((surf_at_bx - 3 / cos(th) - 14) * 64), 0},
                 .velocity = {0, (int16_t)lround(vfall_px * 64), 0}}};
    PlayerRef p = physics_spawn_player(&ball).ref;
    PhysicsObject t = {.object = {.state = ACTIVE, .collider = {.type = RECTANGLE, .shape.rectangle = {PX_TO_FP(HALF_W), PX_TO_FP(half_h), PX_TO_FP(half_d)}}},
        .body = {.position = {(int16_t)lround(cx * 64), (int16_t)lround(cy * 64), (int16_t)lround(zoff * 64)}, .roll = roll}};
    physics_spawn_object(&t);
    *maxpen = 0;
    for (int tick = 0; tick < 120; tick++) {
        const PhysicsObject *b = physics_get_player_by_ref(p);
        Vector3 v = b->body.velocity; v.x = 0; v.z = 0; physics_apply_player_input(p, v);
        tick_physics();
        b = physics_get_player_by_ref(p);
        double rest = surf_at_bx - 3 / cos(th);
        double pen = b->body.position.y / 64.0 - rest;           /* >0: below the resting height */
        if (pen > *maxpen) *maxpen = pen;
        if (pen > 3.5) return 0;                                  /* centre went through the surface */
    }
    return 1;
}
int main(int argc, char **argv) {
    int hh = argc > 1 ? atoi(argv[1]) : 8;
    printf("tile half_h=%d, fall 1.0 px/tick, z centred. rows: roll; columns: ball x -13..+13 (step 2.6); X = fell through\n", hh);
    for (int ri = -2; ri <= 2; ri++) {
        printf("roll %+3d: ", 4 * ri);
        for (double bx = -13; bx <= 13.1; bx += 2.6) { double mp; printf("%c ", caught(6, hh, 4.0 * ri, bx, 1.0, 0.0, &mp) ? '.' : 'X'); }
        puts("");
    }
}
