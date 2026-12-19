/* Reachability sweep: plays whole runs through every level with a steering policy limited to
 * 27 fp/tick. usage: sweep [levels=18] [seeds=30] [vmode vseed]  (vmode/vseed: print the last ticks
 * of one failing run. modes: 0 good, 1 worst edge, 2 never steer, 3 reckless; a 5th arg runs modes up to it) */
#include "demo_course.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char ring[100][400];
static int vmode = -1, vseed = -1;
static GameState g;
static PlayerRef p;
enum { GOOD, ADVERSARIAL, NEVER_STEER, RECKLESS };

/* Raw steering that moves the ball by the wanted sideways distance this tick: main.c scales
 * it by speed / 32, and a stick is analog. */
static int steer_to(const PhysicsObject *b, int target) {
    int speed = physics_get_scroll_speed();
    int d = (target - b->body.position.x) * 32 / (speed > 0 ? speed : 64);
    return d > 27 ? 27 : d < -27 ? -27 : d;
}
/* Aim for the ramp lane of the platform the ball is over or flying toward. A pad's lane is
 * ramp_base.x. Once the ball is past a pad's ramp that pad is behind it, so the next lane is the target. */
static int policy(int mode, const PhysicsObject *b) {
    CoursePad cp[4];
    uint8_t n = demo_course_pads(cp, 4, -PX_TO_FP(60));
    int cur = -1;
    for (int i = 0; i < n; i++)
        if (cp[i].center.z + cp[i].half_d > 0) { cur = i; break; }
    if (cur < 0 || mode == NEVER_STEER) return 0;
    int lane = cp[cur].ramp_base.x;
    if (mode == RECKLESS) {
        /* chase the nearest spike ahead */
        const PhysicsObject *best = NULL;
        for (uint8_t i = 0; i < MAX_OBJECTS; i++) {
            const PhysicsObject *o = physics_get_object_by_idx(i);
            if (o && o->object.kind == BARRIER && o->body.position.z > 0 && (!best || o->body.position.z < best->body.position.z)) best = o;
        }
        return best ? steer_to(b, best->body.position.x) : steer_to(b, lane);
    }
    if (mode == GOOD) return steer_to(b, lane);
    int next = cur + 1 < n ? cp[cur + 1].ramp_base.x : lane;
    int away = next > lane ? -1 : 1;                 /* 4 px off the lane centre, away from the next lane */
    return steer_to(b, lane + away * 64 * 4);
}
int main(int argc, char **argv) {
    if (argc > 4) { vmode = atoi(argv[3]); vseed = atoi(argv[4]); }
    int levels = argc > 1 ? atoi(argv[1]) : 18, seeds = argc > 2 ? atoi(argv[2]) : 30;
    int ticks = levels * 1250;
    for (int mode = GOOD; mode <= (argc > 5 ? atoi(argv[5]) : ADVERSARIAL); mode++) {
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
