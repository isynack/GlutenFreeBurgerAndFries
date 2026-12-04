#include "fp_math.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

// checking tolerances
static void assert_near_i16(int16_t actual, int16_t expected, int16_t tol,
                            const char *label) {
    int32_t diff = abs((int32_t)actual - (int32_t)expected);
    if (diff > tol) {
        // I didnt know you could write like this in C. RUST gotta step up
        printf("FAIL [%s]: expected %d (+/- %d), got %d\n", label, expected,
               tol, actual);
        assert(diff <= tol);
    }
}

static void test_conversions(void) {
    printf("Testing PX/DEG conversions");

    assert(PX_TO_FP(0) == 0);
    assert(PX_TO_FP(1) == 64);
    assert(PX_TO_FP(-5) == -320);
    assert(PX_TO_FP(511) == 32704); // Near max positive int16_t

    assert(FP_TO_PX(64) == 1);
    assert(FP_TO_PX(63) == 0); // Floor truncation
    assert(FP_TO_PX(-64) == -1);
    assert(FP_TO_PX(-1) == -1); // Arithmetic right shift floors toward -inf

    assert(DEG_TO_FP(90) == 5760);
    assert(DEG_TO_FP(180) == 11520);
    assert(DEG_TO_FP(270) == 17280);
    assert(DEG_TO_FP(360) == 23040);
    assert(FP_TO_DEG(DEG_TO_FP(45)) == 45);
}

static void test_arithmetic_and_clamping(void) {
    printf("Testing arithmetic, abs, min/max, clamp");

    // Multiplication: 2.5 * 4.0 = 10.0
    fp6_t a = PX_TO_FP(2) + 32; // 2.5
    fp6_t b = PX_TO_FP(4);      // 4.0
    assert(fp6_mul(a, b) == PX_TO_FP(10));

    // Negative multiplication: -2.5 * 4.0 = -10.0
    assert(fp6_mul((fp6_t)-a, b) == PX_TO_FP(-10));

    // Q1.14 multiplication: 10.0 * 0.5 = 5.0
    assert(fp6_mul_q14(PX_TO_FP(10), Q14_ONE / 2) == PX_TO_FP(5));
    assert(fp6_mul_q14(PX_TO_FP(10), (q14_t)(-Q14_ONE / 2)) == PX_TO_FP(-5));

    // Division: 15.0 / 3.0 = 5.0, 1.0 / 4.0 = 0.25 (16 sub-pixels)
    assert(fp6_div(PX_TO_FP(15), PX_TO_FP(3)) == PX_TO_FP(5));
    assert(fp6_div(PX_TO_FP(1), PX_TO_FP(4)) == 16);
    assert(fp6_div(PX_TO_FP(-1), PX_TO_FP(4)) == -16);

    // Abs, min, max, clamp
    assert(fp6_abs(PX_TO_FP(-7)) == PX_TO_FP(7));
    assert(fp6_abs(PX_TO_FP(7)) == PX_TO_FP(7));
    assert(fp6_min(PX_TO_FP(-3), PX_TO_FP(2)) == PX_TO_FP(-3));
    assert(fp6_max(PX_TO_FP(-3), PX_TO_FP(2)) == PX_TO_FP(2));
    assert(fp6_clamp(PX_TO_FP(15), PX_TO_FP(0), PX_TO_FP(10)) == PX_TO_FP(10));
    assert(fp6_clamp(PX_TO_FP(-5), PX_TO_FP(0), PX_TO_FP(10)) == PX_TO_FP(0));
    assert(fp6_clamp(PX_TO_FP(5), PX_TO_FP(0), PX_TO_FP(10)) == PX_TO_FP(5));
}

static void test_dist_sq(void) {
    printf(
        "Testing 2D squared distance (including > 23px overflow check)...\n");

    // 3-4-5 triangle in pixels -> 3^2 + 4^2 = 25 px^2 -> 25 * 64 = 1600 in
    // Q26.6
    fp6_pro_t d_small = fp6_dist_sq_2d_delta(PX_TO_FP(3), PX_TO_FP(4));
    assert(d_small == (fp6_pro_t)25 * FP_SCALE);

    // Large distance: 100 px along X -> 100^2 = 10,000 px^2 -> 640,000 in Q26.6
    // (Would have overflowed int16_t!)
    fp6_pro_t d_large = fp6_dist_sq_2d_delta(PX_TO_FP(100), 0);
    assert(d_large == (fp6_pro_t)10000 * FP_SCALE);

    Vector2 p1 = {PX_TO_FP(10), PX_TO_FP(20)};
    Vector2 p2 = {PX_TO_FP(13), PX_TO_FP(24)};
    assert(fp6_dist_sq_2d_vec(p1, p2) == (fp6_pro_t)25 * FP_SCALE);
}

static void test_angle_wrap(void) {
    printf("Testing angle wrapping...\n");

    assert(fp6_angle_wrap(0) == 0);
    assert(fp6_angle_wrap(DEG_TO_FP(90)) == DEG_TO_FP(90));
    assert(fp6_angle_wrap(DEG_TO_FP(360)) == 0);
    assert(fp6_angle_wrap(DEG_TO_FP(450)) == DEG_TO_FP(90));
    assert(fp6_angle_wrap(DEG_TO_FP(-90)) == DEG_TO_FP(270));
    assert(fp6_angle_wrap(DEG_TO_FP(-360)) == 0);
    assert(fp6_angle_wrap(DEG_TO_FP(-1)) == DEG_TO_FP(359));
}

static void test_sincos(void) {
    printf("Testing fp_sincos across all 4 quadrants...\n");

    q14_t s, c;

    // 0 deg: sin = 0, cos = 1.0 (16384)
    fp_sincos(0, &s, &c);
    assert(s == 0);
    assert(c == Q14_ONE);

    // 90 deg: sin = 1.0, cos = 0
    fp_sincos(DEG_TO_FP(90), &s, &c);
    assert(s == Q14_ONE);
    assert(c == 0);

    // 180 deg: sin = 0, cos = -1.0
    fp_sincos(DEG_TO_FP(180), &s, &c);
    assert(s == 0);
    assert(c == -Q14_ONE);

    // 270 deg: sin = -1.0, cos = 0
    fp_sincos(DEG_TO_FP(270), &s, &c);
    assert(s == -Q14_ONE);
    assert(c == 0);

    // 45 deg: sin = cos ~= 0.7071 * 16384 = 11585
    fp_sincos(DEG_TO_FP(45), &s, &c);
    assert_near_i16(s, 11585, 2, "sin(45)");
    assert_near_i16(c, 11585, 2, "cos(45)");

    // Negative angle equivalence: -45 deg == 315 deg
    q14_t s_neg, c_neg;
    fp_sincos(DEG_TO_FP(-45), &s_neg, &c_neg);
    assert_near_i16(s_neg, -11585, 2, "sin(-45)");
    assert_near_i16(c_neg, 11585, 2, "cos(-45)");
}

static void test_rotate_vector_2d(void) {
    printf("Testing fp6_rotate_vector_2d...\n");

    Vector2 v = {PX_TO_FP(10), 0}; // (10, 0)

    // 0 deg -> (10, 0)
    Vector2 r0 = fp6_rotate_vector_2d(v, 0);
    assert(r0.x == PX_TO_FP(10) && r0.y == 0);

    // 90 deg -> (0, 10)
    Vector2 r90 = fp6_rotate_vector_2d(v, DEG_TO_FP(90));
    assert(r90.x == 0 && r90.y == PX_TO_FP(10));

    // 180 deg -> (-10, 0)
    Vector2 r180 = fp6_rotate_vector_2d(v, DEG_TO_FP(180));
    assert(r180.x == PX_TO_FP(-10) && r180.y == 0);

    // 270 deg -> (0, -10)
    Vector2 r270 = fp6_rotate_vector_2d(v, DEG_TO_FP(270));
    assert(r270.x == 0 && r270.y == PX_TO_FP(-10));

    // 45 deg -> (~7.07 px = 452 sub-pixels, allow +/- 1 sub-pixel tolerance)
    Vector2 r45 = fp6_rotate_vector_2d(v, DEG_TO_FP(45));
    assert_near_i16(r45.x, 452, 1, "rotate(10,0) 45 deg X");
    assert_near_i16(r45.y, 452, 1, "rotate(10,0) 45 deg Y");
}

// I needed help writing these tests but all good here
int main(void) {
    test_conversions();
    test_arithmetic_and_clamping();
    test_dist_sq();
    test_angle_wrap();
    test_sincos();
    test_rotate_vector_2d();

    printf("\nAll fp_math tests passed!\n");
    return 0;
}
