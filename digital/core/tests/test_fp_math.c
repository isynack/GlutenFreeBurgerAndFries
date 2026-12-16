#include "fp_math.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static void assert_near_i16(int16_t actual, int16_t expected, int16_t tol,
                            const char *label) {
    int32_t diff = (int32_t)labs((int32_t)actual - (int32_t)expected);
    if (diff > tol) {
        printf("FAIL [%s]: expected %d (+/- %d), got %d\n", label, expected,
               tol, actual);
        assert(diff <= tol);
    }
}

static void test_conversions(void) {
    printf("Testing PX/angle conversions...\n");

    assert(PX_TO_FP(0) == 0);
    assert(PX_TO_FP(1) == 64);
    assert(PX_TO_FP(-5) == -320);
    assert(PX_TO_FP(511) == 32704);

    assert(FP_TO_PX(64) == 1);
    assert(FP_TO_PX(63) == 0);
    assert(FP_TO_PX(-64) == -1);
    assert(FP_TO_PX(-1) == -1);

    assert(DEG_TO_ANGLE(90) == 16384);
    assert(DEG_TO_ANGLE(180) == 32768);
    assert(DEG_TO_ANGLE(270) == 49152);
    assert(DEG_TO_ANGLE(360) == 0);
    assert(DEG_TO_ANGLE(-90) == DEG_TO_ANGLE(270));
}

static void test_arithmetic_and_clamping(void) {
    printf("Testing arithmetic, abs, min/max, clamp...\n");

    // Multiplication: 2.5 * 4.0 = 10.0
    fp6_t a = PX_TO_FP(2) + 32;
    fp6_t b = PX_TO_FP(4);
    assert(fp6_mul(a, b) == PX_TO_FP(10));
    assert(fp6_mul((fp6_t)-a, b) == PX_TO_FP(-10));

    // Q1.14 multiplication: 10.0 * 0.5 = 5.0
    assert(fp6_mul_q14(PX_TO_FP(10), Q14_ONE / 2) == PX_TO_FP(5));
    assert(fp6_mul_q14(PX_TO_FP(10), (q14_t)(-Q14_ONE / 2)) == PX_TO_FP(-5));

    // Division
    assert(fp6_div(PX_TO_FP(15), PX_TO_FP(3)) == PX_TO_FP(5));
    assert(fp6_div(PX_TO_FP(1), PX_TO_FP(4)) == 16);
    assert(fp6_div(PX_TO_FP(-1), PX_TO_FP(4)) == -16);

    // Scalar abs, min, max, clamp
    assert(fp6_abs(PX_TO_FP(-7)) == PX_TO_FP(7));
    assert(fp6_abs(PX_TO_FP(7)) == PX_TO_FP(7));
    assert(fp6_min(PX_TO_FP(-3), PX_TO_FP(2)) == PX_TO_FP(-3));
    assert(fp6_max(PX_TO_FP(-3), PX_TO_FP(2)) == PX_TO_FP(2));
    assert(fp6_clamp(PX_TO_FP(15), PX_TO_FP(0), PX_TO_FP(10)) == PX_TO_FP(10));
    assert(fp6_clamp(PX_TO_FP(-5), PX_TO_FP(0), PX_TO_FP(10)) == PX_TO_FP(0));
    assert(fp6_clamp(PX_TO_FP(5), PX_TO_FP(0), PX_TO_FP(10)) == PX_TO_FP(5));

    // Vector clamp (2D & 3D)
    Vector2 v2 = {PX_TO_FP(-10), PX_TO_FP(25)};
    Vector2 c2 =
        vec2_clamp(v2, (Vector2){0, 0}, (Vector2){PX_TO_FP(10), PX_TO_FP(10)});
    assert(c2.x == 0 && c2.y == PX_TO_FP(10));

    Vector3 v3 = {PX_TO_FP(-5), PX_TO_FP(5), PX_TO_FP(50)};
    Vector3 c3 =
        vec3_clamp(v3, (Vector3){0, 0, 0},
                   (Vector3){PX_TO_FP(10), PX_TO_FP(10), PX_TO_FP(10)});
    assert(c3.x == 0 && c3.y == PX_TO_FP(5) && c3.z == PX_TO_FP(10));
}

static void test_dist_sq_and_sqrt(void) {
    printf("Testing Q20.12 squared distance and fp6_sqrt_pro...\n");

    const fp6_pro_t SQ_SCALE = (fp6_pro_t)FP_SCALE * FP_SCALE; // 4096

    // 3-4-5 triangle -> 25 * 4096 = 102400
    Vector2 p345 = {PX_TO_FP(3), PX_TO_FP(4)};
    fp6_pro_t d_small = vec2_dist_sq(p345);
    assert(d_small == (fp6_pro_t)25 * SQ_SCALE);
    assert(fp6_sqrt_pro(d_small) == PX_TO_FP(5));

    // Large distance: 100 px -> 100^2 * 4096 = 40,960,000 (int32_t safe)
    Vector2 p_large = {PX_TO_FP(100), 0};
    fp6_pro_t d_large = vec2_dist_sq(p_large);
    assert(d_large == (fp6_pro_t)10000 * SQ_SCALE);
    assert(fp6_sqrt_pro(d_large) == PX_TO_FP(100));

    // Delta between two 2D points
    Vector2 p1 = {PX_TO_FP(10), PX_TO_FP(20)};
    Vector2 p2 = {PX_TO_FP(13), PX_TO_FP(24)};
    Vector2 p_delta = vec2_subtract(p2, p1);
    assert(vec2_dist_sq(p_delta) == (fp6_pro_t)25 * SQ_SCALE);

    // 3D squared distance: (2, 3, 6) -> 4 + 9 + 36 = 49 -> sqrt = 7 px
    Vector3 v3 = {PX_TO_FP(2), PX_TO_FP(3), PX_TO_FP(6)};
    fp6_pro_t d3_sq = vec3_dist_sq(v3);
    assert(d3_sq == (fp6_pro_t)49 * SQ_SCALE);
    assert(fp6_sqrt_pro(d3_sq) == PX_TO_FP(7));
    assert(fp6_sqrt_pro(0) == 0);
    assert(fp6_sqrt_pro(-100) == 0);
}

static void test_pro_vectors_and_overflow(void) {
    printf(
        "Testing Vector2Pro / Vector3Pro scale, div, shr, and overflow...\n");

    // scale_pro -> div_pro (exact normalize-and-scale pattern from sphere
    // collider)
    Vector3 delta = {PX_TO_FP(30), PX_TO_FP(40), 0}; // dist = 50 px
    fp6_t radius = PX_TO_FP(10);
    fp6_t dist = fp6_sqrt_pro(vec3_dist_sq(delta));
    assert(dist == PX_TO_FP(50));

    Vector3Pro scaled = vec3_scale_pro(delta, radius);
    DemoteVector3 norm_r = vec3_div_pro(scaled, dist);
    assert(!norm_r.overflow);
    assert(norm_r.res.x == PX_TO_FP(6) && norm_r.res.y == PX_TO_FP(8) &&
           norm_r.res.z == 0);

    // scale_pro -> shr_pro (fixed-point multiply by 0.5)
    Vector3 v = {PX_TO_FP(12), PX_TO_FP(-8), PX_TO_FP(4)};
    DemoteVector3 half = vec3_shr_pro(vec3_scale_pro(v, 32), FP_SHIFT);
    assert(!half.overflow);
    assert(half.res.x == PX_TO_FP(6) && half.res.y == PX_TO_FP(-4) &&
           half.res.z == PX_TO_FP(2));

    // Overflow detection on demotion (> 511 px = > 32767)
    Vector3 big = {PX_TO_FP(400), 0, 0};
    Vector3Pro too_big = vec3_sub_pro(big, (Vector3){PX_TO_FP(-400), 0, 0});
    DemoteVector3 overflowed = vec3_from_pro(too_big);
    assert(overflowed.overflow);

    // 2D Pro equivalents
    Vector2 v2 = {PX_TO_FP(20), PX_TO_FP(-10)};
    DemoteVector2 d2_div =
        vec2_div_pro(vec2_scale_pro(v2, PX_TO_FP(3)), PX_TO_FP(2));
    assert(!d2_div.overflow && d2_div.res.x == PX_TO_FP(30) &&
           d2_div.res.y == PX_TO_FP(-15));

    DemoteVector2 d2_shr = vec2_shr_pro(vec2_scale_pro(v2, 32), FP_SHIFT);
    assert(!d2_shr.overflow && d2_shr.res.x == PX_TO_FP(10) &&
           d2_shr.res.y == PX_TO_FP(-5));
}

static void test_angle_wrap(void) {
    printf("Testing binary angle wrapping...\n");

    angle_t a = DEG_TO_ANGLE(270);
    a = (angle_t)(a + DEG_TO_ANGLE(180));
    assert(a == DEG_TO_ANGLE(90));

    a = 0;
    a = (angle_t)(a - DEG_TO_ANGLE(90));
    assert(a == DEG_TO_ANGLE(270));

    assert(fp_sin(DEG_TO_ANGLE(450)) == fp_sin(DEG_TO_ANGLE(90)));
}

static void test_sincos(void) {
    printf("Testing fp_sin and fp_cos across all 4 quadrants...\n");

    assert(fp_sin(0) == 0 && fp_cos(0) == Q14_ONE);
    assert(fp_sin(DEG_TO_ANGLE(90)) == Q14_ONE &&
           fp_cos(DEG_TO_ANGLE(90)) == 0);
    assert(fp_sin(DEG_TO_ANGLE(180)) == 0 &&
           fp_cos(DEG_TO_ANGLE(180)) == -Q14_ONE);
    assert(fp_sin(DEG_TO_ANGLE(270)) == -Q14_ONE &&
           fp_cos(DEG_TO_ANGLE(270)) == 0);

    assert_near_i16(fp_sin(DEG_TO_ANGLE(45)), 11585, 2, "sin(45)");
    assert_near_i16(fp_cos(DEG_TO_ANGLE(45)), 11585, 2, "cos(45)");
    assert_near_i16(fp_sin(DEG_TO_ANGLE(-45)), -11585, 2, "sin(-45)");
    assert_near_i16(fp_cos(DEG_TO_ANGLE(-45)), 11585, 2, "cos(-45)");
}

static void test_asin(void) {
    printf("Testing fp_asin...\n");

    assert(fp_asin(0) == 0);
    assert(fp_asin(Q14_ONE) == DEG_TO_ANGLE(90));
    assert(fp_asin(-Q14_ONE) == DEG_TO_ANGLE(-90));

    // Round trip within one table step (360 / 256 deg)
    int16_t deg;
    for (deg = -90; deg <= 90; deg += 15) {
        angle_t a = DEG_TO_ANGLE(deg);
        angle_t back = fp_asin(fp_sin(a));
        assert_near_i16((int16_t)back, (int16_t)a, 256, "asin(sin(a))");
    }
}

static void test_isqrt(void) {
    printf("Testing fp_isqrt32...\n");

    assert(fp_isqrt32(0) == 0);
    assert(fp_isqrt32(1) == 1);
    assert(fp_isqrt32(15) == 3);
    assert(fp_isqrt32(16) == 4);
    assert(fp_isqrt32(UINT32_MAX) == 65535);
}

static void test_rotate_vectors(void) {
    printf("Testing fp6_rotate_vector_2d and vec3_rotate_z...\n");

    Vector2 v = {PX_TO_FP(10), 0};

    Vector2 r0 = fp6_rotate_vector_2d(v, 0);
    assert(r0.x == PX_TO_FP(10) && r0.y == 0);

    Vector2 r90 = fp6_rotate_vector_2d(v, DEG_TO_ANGLE(90));
    assert(r90.x == 0 && r90.y == PX_TO_FP(10));

    Vector2 r180 = fp6_rotate_vector_2d(v, DEG_TO_ANGLE(180));
    assert(r180.x == PX_TO_FP(-10) && r180.y == 0);

    Vector2 r270 = fp6_rotate_vector_2d(v, DEG_TO_ANGLE(270));
    assert(r270.x == 0 && r270.y == PX_TO_FP(-10));

    Vector2 r45 = fp6_rotate_vector_2d(v, DEG_TO_ANGLE(45));
    assert_near_i16(r45.x, 452, 1, "rotate(10,0) 45 deg X");
    assert_near_i16(r45.y, 452, 1, "rotate(10,0) 45 deg Y");

    // 3D Z-roll preserves Z coordinate and inverse rotation restores original
    Vector3 v3 = {PX_TO_FP(10), PX_TO_FP(4), PX_TO_FP(77)};
    Vector3 rz = vec3_rotate_z(v3, DEG_TO_ANGLE(90));
    assert(rz.x == PX_TO_FP(-4) && rz.y == PX_TO_FP(10) &&
           rz.z == PX_TO_FP(77));

    Vector3 rz_back = vec3_rotate_z(rz, DEG_TO_ANGLE(-90));
    assert(rz_back.x == v3.x && rz_back.y == v3.y && rz_back.z == v3.z);
}

static void test_vec3_dot_and_project(void) {
    printf("Testing vec3_dot and vec3_project...\n");

    // Orthogonal vectors -> dot = 0, project = {0, 0, 0}
    Vector3 vx = {PX_TO_FP(5), 0, 0};
    Vector3 vy = {0, PX_TO_FP(3), 0};
    assert(vec3_dot(vx, vy) == 0);
    Vector3 p_orth = vec3_project(vx, vy);
    assert(vec3_is_zero(p_orth));

    // Zero target vector -> safe {0, 0, 0} (no divide-by-zero)
    Vector3 p_zero = vec3_project(vx, (Vector3){0, 0, 0});
    assert(vec3_is_zero(p_zero));

    // Velocity {4, 6, 0} hitting floor normal {0, -2, 0} -> normal component
    // {0, 6, 0}
    Vector3 vel = {PX_TO_FP(4), PX_TO_FP(6), 0};
    Vector3 floor_n = {0, PX_TO_FP(-2), 0};
    Vector3 v_norm = vec3_project(vel, floor_n);
    assert(v_norm.x == 0 && v_norm.y == PX_TO_FP(6) && v_norm.z == 0);

    Vector3 slide = vec3_subtract(vel, v_norm);
    assert(slide.x == PX_TO_FP(4) && slide.y == 0 && slide.z == 0);

    // 45-degree diagonal surface normal {-2, -2, 0} with velocity {0, 6, 0}
    // proj of (0, 6) onto (-2, -2) = (3, 3) -> sliding vel = (0, 6) - (3, 3) =
    // (-3, 3)
    Vector3 diag_n = {PX_TO_FP(-2), PX_TO_FP(-2), 0};
    Vector3 fall_vel = {0, PX_TO_FP(6), 0};
    Vector3 diag_norm = vec3_project(fall_vel, diag_n);
    assert(diag_norm.x == PX_TO_FP(3) && diag_norm.y == PX_TO_FP(3) &&
           diag_norm.z == 0);

    Vector3 diag_slide = vec3_subtract(fall_vel, diag_norm);
    assert(diag_slide.x == PX_TO_FP(-3) && diag_slide.y == PX_TO_FP(3) &&
           diag_slide.z == 0);
}

int main(void) {
    test_conversions();
    test_arithmetic_and_clamping();
    test_dist_sq_and_sqrt();
    test_pro_vectors_and_overflow();
    test_angle_wrap();
    test_sincos();
    test_asin();
    test_isqrt();
    test_rotate_vectors();
    test_vec3_dot_and_project();

    printf("\nAll fp_math tests passed!\n");
    return 0;
}
