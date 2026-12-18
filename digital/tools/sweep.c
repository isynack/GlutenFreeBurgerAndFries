/* Reachability sweep: plays whole runs through every level with a steering policy limited to
 * 27 fp/tick. usage: sweep [levels=18] [seeds=30] [vmode vseed]  (vmode/vseed: print the last ticks
 * of one failing run. modes: 0 good, 1 worst edge, 2 never steer) */
#include "demo_course.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char ring[100][400];
static GameState g;
static PlayerRef p;
enum { GOOD, ADVERSARIAL, NEVER_STEER };

static int steer_to(const PhysicsObject *b, int target) {
    int d = target - b->body.position.x;
    return d > 27 ? 27 : d < -27 ? -27 : d;
}
static int policy(int mode, const PhysicsObject *b) {
    CoursePad cp[4];
    uint8_t n = demo_course_pads(cp, 4, -PX_TO_FP(60));
    int cur = -1;
    for (int i = 0; i < n; i++)
        if (cp[i].center.z + cp[i].half_d > 0 && cp[i].center.z - cp[i].half_d <= 64 * 3) { cur = i; break; }
    if (cur < 0) return 0;
    int curx = cp[cur].ramp_base.x;
    int next = cur + 1 < n ? cp[cur + 1].ramp_base.x : curx;
    int ramp_front = cp[cur].ramp_base.z - cp[cur].ramp_half_d;
    if (mode == NEVER_STEER) return 0;
    if (b->body.position.z < ramp_front - 64 * 0) {        /* before the ramp */
        if (mode == GOOD) return steer_to(b, curx);
        int away = next > curx ? -1 : 1;                     /* worst edge: far side from next pad */
        return steer_to(b, curx + away * 64 * 10);
    }
    return steer_to(b, next);                                /* from takeoff on: run for the next pad */
}
static int vmode = -1, vseed = -1;
int main(int argc, char **argv) {
    if (argc > 4) { vmode = atoi(argv[3]); vseed = atoi(argv[4]); }
    int levels = argc > 1 ? atoi(argv[1]) : 18, seeds = argc > 2 ? atoi(argv[2]) : 30;
    int ticks = levels * 1250;
    for (int mode = GOOD; mode <= ADVERSARIAL; mode++) {
        int fails = 0, fb = 0;
        int fail_level[40] = {0};
        for (int seed = 1; seed <= seeds; seed++) {
            game_reset(&g);
            demo_course_seed((uint16_t)(seed * 2654435761u >> 7) | 1);
            if (!demo_start(&p)) { puts("start failed"); return 1; }
            physics_set_scroll_speed(g.progress.speed);
            for (int t = 0; t < ticks; t++) {
                const PhysicsObject *b = physics_get_player_by_ref(p);
                int st = policy(mode, b);
                if (mode == vmode && seed == vseed) {
                    CoursePad cp[4]; uint8_t n = demo_course_pads(cp, 4, -PX_TO_FP(60));
                    snprintf(ring[t % 100], 400, "t=%4d x=%6.2f y=%6.2f vy=%5.2f z=%5.2f st=%3d |", t, b->body.position.x/64.0, b->body.position.y/64.0, b->body.velocity.y/64.0, b->body.position.z/64.0, st);
                    for (int i = 0; i < n && i < 3; i++) {
                        char tmp[100]; snprintf(tmp, 100, " P%d[z %6.1f..%6.1f ytop %6.2f x %5.1f roll %4d]", i, (cp[i].center.z - cp[i].half_d)/64.0, (cp[i].center.z + cp[i].half_d)/64.0, cp[i].ramp_base.y/64.0, cp[i].ramp_base.x/64.0, (int)(int16_t)cp[i].roll);
                        strcat(ring[t % 100], tmp);
                    }
                }
                if (!demo_prepare(p, (int16_t)st)) { printf("prepare failed seed=%d t=%d\n", seed, t); fails++; break; }
                tick_physics();
                game_after_physics_with_events(&g, p, PX_TO_FP(16), false, demo_crashed(p));
                if (g.phase != GAME_RUNNING) {
                    const PhysicsObject *bb = physics_get_player_by_ref(p);
                    if (fails < 6) printf("  [mode %d] seed=%d level=%d (tick %d in level) speed=%d phase=%d ball=(%.1f,%.1f,%.1f)\n", mode, seed, g.progress.level, g.progress.ticks, g.progress.speed, g.phase,
                           bb->body.position.x / 64.0, bb->body.position.y / 64.0, bb->body.position.z / 64.0);
                    if (mode == vmode && seed == vseed) for (int k = 80; k >= 0; k -= 2) puts(ring[(t - k + 100) % 100]);
                    fail_level[g.progress.level]++; fails++; break; }
            }
            fb += demo_course_fallbacks();
        }
        printf("mode %d: %d/%d runs died, %d fallback pads; deaths by level:", mode, fails, seeds, fb);
        for (int l = 1; l < 40; l++) if (fail_level[l]) printf(" L%d:%d", l, fail_level[l]);
        puts("");
    }
}
/* platform stubs so the core library links */
void platform_draw_row(uint8_t y, uint8_t x0, uint8_t x1, const uint16_t *l) { (void)y; (void)x0; (void)x1; (void)l; }
void platform_play_sound(uint8_t c, uint8_t s) { (void)c; (void)s; }
