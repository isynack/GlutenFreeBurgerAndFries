/* Pushes slab vertices through the real S3L world matrix and compares them with the physics rotation.
 * Catches a flipped or mis-scaled roll. Includes main.c to reach its static models. */
/* Single translation unit with main.c so we can look at the static models. */
#include "../core/src/main.c"
#include <stdio.h>
#include <math.h>
static uint16_t clock_ms = 100;
uint16_t platform_get_ticks(void) { return clock_ms; }
void platform_get_input(PlatformInput *i) { *i = (PlatformInput){.l_stick_x = 512}; }
void platform_frame_end(void) {}
void platform_frame_begin(void) {}
void platform_draw_row(uint8_t y, uint8_t x0, uint8_t x1, const uint16_t *l) { (void)y; (void)x0; (void)x1; (void)l; }
void platform_play_cue(GameCue c) { (void)c; }
void platform_music(bool p) { (void)p; }
void platform_music_pause(bool p) { (void)p; }
void platform_play_sound(uint8_t c, uint8_t s) { (void)c; (void)s; }
int main(void) {
    init_core();
    double worst = 0; int checked = 0;
    for (int f = 0; f < 400; f++) {
        clock_ms = (uint16_t)(clock_ms + 29);
        core_frame();
        CoursePad cp[PAD_VIS];
        uint8_t n = demo_course_pads(cp, PAD_VIS, -PX_TO_FP(CLIP_BEHIND));
        for (uint8_t i = 0; i < n; i++) {
            if (cp[i].roll == 0) continue;
            S3L_Mat4 m; S3L_makeWorldMatrix(models[SLAB + i].transform, m);
            /* local top-right edge (+1,+1,0) and top-left (-1,+1,0) in unit-mesh coordinates */
            for (int side = -1; side <= 1; side += 2) {
                S3L_Vec4 v = {side * S3L_F, S3L_F, 0, S3L_F};
                S3L_vec3Xmat4(&v, m);
                /* physics expectation: centre + R(roll) * (side*half_w, -half_h), then y flipped for S3L */
                Vector2 off = fp6_rotate_vector_2d((Vector2){(fp6_t)(side * cp[i].half_w), (fp6_t)-cp[i].half_h}, cp[i].roll);
                double ex = cp[i].center.x + off.x, ey = -(cp[i].center.y + off.y);
                double err = fabs(v.x - ex) + fabs(v.y - ey);
                if (err > worst) { worst = err; printf("roll=%d side=%d half_w=%d half_h=%d got (%d,%d) want (%.0f,%.0f) center (%d,%d) rot=%d\n", (int16_t)cp[i].roll, side, cp[i].half_w, cp[i].half_h, (int)v.x, (int)v.y, ex, ey, cp[i].center.x, cp[i].center.y, (int)models[SLAB+i].transform.rotation.z); }
                checked++;
            }
        }
    }
    printf("checked %d edge points, worst mismatch %.1f fp (= %.2f px)\n", checked, worst, worst / 64);
}
