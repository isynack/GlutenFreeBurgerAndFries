/* Counts jump_window iterations per planned pad (build.sh plancost patches a copy of demo_course.c). */
#include "demo_course.h"
#include <stdio.h>
extern unsigned long g_iters, g_calls, g_max_call;
static GameState g; static PlayerRef p;
void platform_draw_row(uint8_t y, uint8_t x0, uint8_t x1, const uint16_t *l) { (void)y; (void)x0; (void)x1; (void)l; }
void platform_play_sound(uint8_t c, uint8_t s) { (void)c; (void)s; }
int main(void) {
    for (int seed = 1; seed <= 40; seed++) {
        game_reset(&g); demo_course_seed((uint16_t)(seed * 40503u)); demo_start(&p); physics_set_scroll_speed(g.progress.speed);
        for (int t = 0; t < 18 * 1250; t++) {
            const PhysicsObject *b = physics_get_player_by_ref(p);
            CoursePad cp[4]; uint8_t n = demo_course_pads(cp, 4, -PX_TO_FP(60)); int cur = 0;
            for (int i = 0; i < n; i++) if (cp[i].center.z + cp[i].half_d > 0) { cur = i; break; }
            int tx = cp[cur].ramp_base.x; /* the ramp lane of the pad the ball is over or flying toward */
            int sp = physics_get_scroll_speed(); int d = (tx - b->body.position.x) * 32 / (sp > 0 ? sp : 64); d = d > 27 ? 27 : d < -27 ? -27 : d;
            demo_prepare(p, (int16_t)d); tick_physics(); game_after_physics_with_events(&g, p, PX_TO_FP(16), false, demo_crashed(p));
            if (g.phase != GAME_RUNNING) break;
        }
    }
    printf("add_pad calls (3 tries max each): %lu, jump_window calls %lu, inner iterations total %lu, avg/call %.0f, worst call %lu\n", g_calls, g_calls, g_iters, (double)g_iters / g_calls, g_max_call);
}
