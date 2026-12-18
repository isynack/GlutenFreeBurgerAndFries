/* Tick-by-tick trace of one run with a fixed starting speed (ball, pad and next-pad positions).
 * usage: trace <speed> <seed> <from_tick> <to_tick>. Fixed speed starts pad 0 off-plan, so it is for looking, not for pass/fail. */
#include "demo_course.h"
#include <stdio.h>
#include <stdlib.h>
static GameState g; static PlayerRef p;
void platform_draw_row(uint8_t y, uint8_t x0, uint8_t x1, const uint16_t *l) { (void)y; (void)x0; (void)x1; (void)l; }
void platform_play_sound(uint8_t c, uint8_t s) { (void)c; (void)s; }
int main(int argc, char **argv) {
    int s = atoi(argv[1]), seed = atoi(argv[2]), from = atoi(argv[3]), to = atoi(argv[4]);
    game_reset(&g); g.progress.speed = (int16_t)s;
    demo_course_seed((uint16_t)(seed * 2654435761u >> 7) | 1);
    demo_start(&p); physics_set_scroll_speed((int16_t)s);
    for (int t = 0; t < to; t++) {
        const PhysicsObject *b = physics_get_player_by_ref(p);
        CoursePad cp[4]; uint8_t n = demo_course_pads(cp, 4, -PX_TO_FP(60));
        int cur = 0; for (int i = 0; i < n; i++) if (cp[i].center.z + cp[i].half_d > 0) { cur = i; break; }
        int next = cur + 1 < n ? cp[cur+1].ramp_base.x : cp[cur].ramp_base.x;
        int d = next - b->body.position.x; if (d > 27) d = 27; if (d < -27) d = -27;
        if (b->body.position.z < cp[cur].ramp_base.z - cp[cur].ramp_half_d) d = cp[cur].ramp_base.x - b->body.position.x > 27 ? 27 : (cp[cur].ramp_base.x - b->body.position.x < -27 ? -27 : cp[cur].ramp_base.x - b->body.position.x);
        demo_prepare(p, (int16_t)d); tick_physics();
        game_after_physics_with_events(&g, p, PX_TO_FP(16), false, demo_crashed(p));
        b = physics_get_player_by_ref(p);
        n = demo_course_pads(cp, 4, -PX_TO_FP(60));
        cur = 0; for (int i = 0; i < n; i++) if (cp[i].center.z + cp[i].half_d > 0) { cur = i; break; }
        if (t >= from) {
            double ayc = cp[cur].ramp_base.y / 64.0;
            printf("t=%3d ball x=%6.2f y=%6.2f vy=%6.2f z=%5.2f | padA y=%6.2f roll=%d rampEnd=%7.2f hAbove=%6.2f", t, b->body.position.x/64.0, b->body.position.y/64.0, b->body.velocity.y/64.0, b->body.position.z/64.0,
                   ayc, (int)(int16_t)cp[cur].roll, (cp[cur].ramp_base.z + cp[cur].ramp_half_d)/64.0, ayc - b->body.position.y/64.0);
            if (cur + 1 < n) printf(" | next front=%7.2f top y=%6.2f roll=%d", (cp[cur+1].center.z - cp[cur+1].half_d)/64.0, cp[cur+1].ramp_base.y/64.0, (int)(int16_t)cp[cur+1].roll);
            printf(" ph=%d\n", g.phase);
        }
        if (g.phase != GAME_RUNNING) break;
    }
}
