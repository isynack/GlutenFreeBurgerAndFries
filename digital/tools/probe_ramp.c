/* RAMP collider in isolation: ball (z pinned back to 0 each tick) with a ramp scrolling under it.
 * Report how often contact is detected while the ball should be on the slope, and ball z/y error. */
#include "physics.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
int main(void) {
    for (int H = 6; H <= 12; H += 6) for (int L = 24; L <= 48; L += 24) {
        physics_init();
        PhysicsObject ball = {.object = {.state = ACTIVE, .collider = {.type = SPHERE, .shape.sphere = {PX_TO_FP(3)}}},
                              .body = {.gravity_enabled = true}};
        PlayerRef p = physics_spawn_player(&ball).ref;
        PhysicsObject ramp = {.object = {.state = ACTIVE, .collider = {.type = RAMP, .shape.ramp = {PX_TO_FP(24), PX_TO_FP(H), PX_TO_FP(L)}}},
                              .body = {.position = {0, -PX_TO_FP(H)/2 + PX_TO_FP(3), PX_TO_FP(L/2 + 6)}}};
        physics_spawn_object(&ramp);
        physics_set_scroll_speed(64);
        int on = 0, detected = 0; double worst = 0, zmin = 0;
        for (int t = 0; t < (L + 12) * 1; t++) {
            const PhysicsObject *b = physics_get_player_by_ref(p);
            Vector3 v = b->body.velocity; v.x = 0; v.z = (int16_t)-b->body.position.z; physics_apply_player_input(p, v);
            tick_physics();
            b = physics_get_player_by_ref(p);
            const PhysicsObject *o = physics_get_object_by_idx(0);
            double zf = (o->body.position.z - PX_TO_FP(L) / 2) / 64.0;   /* front (low) edge */
            double bz = b->body.position.z / 64.0;
            double rel = bz - zf;
            if (rel < 0 || rel > L) continue;
            double surf = (3.0 - (double)H * rel / L);                      /* y-down surface height */
            double ideal = surf - 3.0 * sqrt(1 + (double)H * H / ((double)L * L));
            double err = b->body.position.y / 64.0 - ideal;
            on++; uint8_t n; physics_get_player_hits(p, &n); detected += n > 0;
            if (fabs(err) > fabs(worst)) worst = err;
            if (bz < zmin) zmin = bz;
        }
        printf("ramp H=%2d L=%2d: ticks on slope=%2d, contact detected on %3d%%, worst y error=%+6.2f px, ball z pushed back to %.2f px\n",
               H, L, on, on ? 100 * detected / on : 0, worst, zmin);
    }
}
