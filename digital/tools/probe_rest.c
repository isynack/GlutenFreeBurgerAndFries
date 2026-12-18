/* How well does a resting ball track a (rolled) box top as the box slides under it?
 * Sweep box half_d / half_h / roll. Report worst ball dip below the exact rest height. */
#include "physics.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

static double run(int half_d, int half_h, double roll_deg, int speed, double ball_x, int *miss_ticks) {
    int rise = speed / 16;
    physics_init();
    PhysicsObject ball = {.object = {.state = ACTIVE, .collider = {.type = SPHERE, .shape.sphere = {PX_TO_FP(3)}}},
                          .body = {.gravity_enabled = true, .position = {(int16_t)(ball_x * 64), (int16_t)(64.0 * (3.0 + ball_x * tan(roll_deg * M_PI / 180.0) - 3.0 / cos(roll_deg * M_PI / 180.0))), 0}}};
    PlayerRef p = physics_spawn_player(&ball).ref;
    angle_t roll = (angle_t)(int16_t)lround(roll_deg / 360.0 * 65536.0);
    /* top surface at centre line y=3px; centre is half_h below that */
    PhysicsObject box = {.object = {.state = ACTIVE, .collider = {.type = RECTANGLE,
                          .shape.rectangle = {PX_TO_FP(24), PX_TO_FP(half_h), PX_TO_FP(half_d)}}},
                         .body = {.position = {0, PX_TO_FP(3 + half_h), PX_TO_FP(half_d - 4)},
                                  .velocity = {0, (int16_t)-rise, 0}, .roll = roll}};
    physics_spawn_object(&box);
    physics_set_scroll_speed((int16_t)speed);
    double worst = 0; int miss = 0, n = 0;
    double t = tan(roll_deg * M_PI / 180.0);
    for (int tick = 0; tick < (2 * half_d - 8) * 64 / speed; tick++) {
        const PhysicsObject *b = physics_get_player_by_ref(p);
        Vector3 v = b->body.velocity; v.x = 0; v.z = 0; physics_apply_player_input(p, v);
        tick_physics();
        b = physics_get_player_by_ref(p);
        const PhysicsObject *o = physics_get_object_by_idx(0);
        double bz = b->body.position.z / 64.0, oz = o->body.position.z / 64.0;
        if (fabs(bz - oz) > half_d - 1) continue;          /* ball is over the box */
        /* exact rest: sphere centre r above the rolled top surface, along the normal */
        double oy = o->body.position.y / 64.0 - half_h;     /* top at centre line */
        double surf = oy + (ball_x) * t;                    /* y-down: sign tested below */
        double rest = surf - 3.0 / cos(roll_deg * M_PI / 180.0);
        double dip = b->body.position.y / 64.0 - rest;
        if (fabs(dip) > fabs(worst)) worst = dip;
        n++;
        uint8_t hn; physics_get_player_hits(p, &hn); if (!hn) miss++;
    }
    *miss_ticks = n ? 100 * miss / n : 0;
    return worst;
}
int main(void) {
    int cfgs[][2] = {{8, 8}, {8, 10}, {8, 12}, {6, 8}, {6, 10}, {10, 10}, {10, 12}};
    for (unsigned i = 0; i < sizeof cfgs / sizeof cfgs[0]; i++) {
        for (int sp = 64; sp <= 192; sp += 128) {
            double wd = 0; int wm = 0, falls = 0;
            for (int ri = -1; ri <= 1; ri++) for (int bx = -16; bx <= 16; bx += 8) {
                int m; double w = run(cfgs[i][0], cfgs[i][1], 8.0 * ri, sp, bx, &m);
                if (w > 20) falls++;
                if (fabs(w) > fabs(wd) && w < 20) wd = w;
            }
            printf("tile half_d=%2d half_h=%2d speed=%3d  worst sink %+5.2f px, fell through in %d of 15 runs\n", cfgs[i][0], cfgs[i][1], sp, wd, falls);
        }
    }
}
