/* Real core_frame() driven by a competent steering policy; dumps chosen frames as PPM.
 * usage: frames <prefix> <frames> [snap_from snap_count snap_step]   (snap_from -2: dump frames while the ball is in a tunnel)
 * Built with TRI_STATS (build.sh frames-stats) it also reports triangles per frame and per model. */
#include "audio.h"
#include "demo_course.h"
#include "physics.h"
#include "raster.h"
#include "platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef TRI_STATS
extern unsigned g_tri_added, g_tri_attempts, g_cls[4];
#else
static unsigned g_tri_added, g_tri_attempts, g_cls[4];
#endif
uint16_t raster_dropped(void);
static uint16_t clock_ms = 100;
static PlatformInput controls = {.l_stick_x = 512};
static uint16_t fb[SCREEN_HEIGHT][SCREEN_WIDTH];
uint16_t platform_get_ticks(void) { return clock_ms; }
void platform_get_input(PlatformInput *i) { *i = controls; }
void platform_frame_end(void) {}
void platform_frame_begin(void) {}
void platform_draw_row(uint8_t y, uint8_t x0, uint8_t x1, const uint16_t *line) { memcpy(&fb[y][x0], &line[x0], (size_t)(x1 - x0 + 1) * 2); }
void platform_play_cue(GameCue c) { (void)c; }
void platform_music(bool p) { (void)p; }
void platform_music_pause(bool p) { (void)p; }
void platform_play_sound(uint8_t c, uint8_t s) { (void)c; (void)s; }
static void dump(const char *name) {
    FILE *f = fopen(name, "wb");
    fprintf(f, "P6\n%d %d\n255\n", (int)SCREEN_WIDTH, (int)SCREEN_HEIGHT);
    for (int y = 0; y < (int)SCREEN_HEIGHT; y++) for (int x = 0; x < (int)SCREEN_WIDTH; x++) {
        uint16_t c = fb[y][x]; fputc((c >> 8) & 0xF8, f); fputc((c >> 3) & 0xFC, f); fputc((c << 3) & 0xF8, f);
    }
    fclose(f);
}
static int steer_policy(void) {
    const PhysicsObject *ball = physics_get_player_by_ref(0 ? (PlayerRef){0,0} : (PlayerRef){0, 1});
    if (!ball) return 0;
    CoursePad p[4]; uint8_t n = demo_course_pads(p, 4, -PX_TO_FP(60));
    int cur = -1; for (int i = 0; i < n; i++) if (p[i].center.z + p[i].half_d > 0) { cur = i; break; }
    if (cur < 0) return 0;
    int target = p[cur].ramp_base.x; /* the ramp lane of the platform the ball is over or flying toward */
    int sp = physics_get_scroll_speed(); int d = (target - ball->body.position.x) * 32 / (sp > 0 ? sp : 64); return d > 27 ? 27 : d < -27 ? -27 : d;
}
int main(int argc, char **argv) {
    const char *prefix = argv[1]; int frames = atoi(argv[2]); int snap_from = argc > 3 ? atoi(argv[3]) : -1, snap_n = argc > 4 ? atoi(argv[4]) : 0, snap_step = argc > 5 ? atoi(argv[5]) : 1;
    init_core();
    unsigned long csum[4] = {0}; unsigned cmax[4] = {0};
    unsigned max_t = 0, over = 0, sum = 0, dropped_frames = 0; unsigned long total = 0;
    for (int i = 1; i <= frames; i++) {
        clock_ms = (uint16_t)(clock_ms + 29);
        int st = steer_policy();
        controls.l_stick_x = (uint16_t)(st >= 0 ? 448 - 16 * st : 576 - 16 * st);
        if (controls.l_stick_x > 1023) controls.l_stick_x = 1023;
        g_tri_added = g_tri_attempts = 0; memset(g_cls, 0, sizeof g_cls);
        if (!core_frame()) break;
        if (g_tri_attempts > max_t) max_t = g_tri_attempts;
        if (raster_dropped()) dropped_frames++;
        sum += g_tri_attempts; total++; for (int k = 0; k < 4; k++) { csum[k] += g_cls[k]; if (g_cls[k] > cmax[k]) cmax[k] = g_cls[k]; }
        static int tun_shots; static int tun_gap;
        if (snap_from == -2 && demo_course_in_tunnel() && tun_shots < snap_n && (tun_gap++ % snap_step) == 0) { char n[256]; snprintf(n, sizeof n, "%s_%04d.ppm", prefix, i); dump(n); tun_shots++; }
        if (snap_from >= 0 && i >= snap_from && i < snap_from + snap_n * snap_step && (i - snap_from) % snap_step == 0) { char n[256]; snprintf(n, sizeof n, "%s_%04d.ppm", prefix, i); dump(n); }
        if (demo_state()->phase != GAME_RUNNING) { printf("DIED at frame %d phase %d\n", i, demo_state()->phase); break; }
    }
    (void)over;
#ifndef TRI_STATS
    puts("(triangle counts need: build.sh frames-stats)");
#endif
    printf("per model (avg/max): ball %.1f/%u  coins %.1f/%u  slabs %.1f/%u  ramps %.1f/%u\n", (double)csum[0]/total, cmax[0], (double)csum[1]/total, cmax[1], (double)csum[2]/total, cmax[2], (double)csum[3]/total, cmax[3]);
    printf("frames=%lu triangles/frame avg=%.1f max=%u (cap %d), frames with drops=%u, coins=%u level=%u\n", total, (double)sum / (double)total, max_t, RASTER_MAX_TRIS, dropped_frames, (unsigned)demo_state()->coins, demo_state()->progress.level);
}
