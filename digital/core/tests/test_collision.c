#include "collision.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static void assert_vec3_near(Vector3 actual, Vector3 expected, fp6_t tol,
                             const char *label) {
    int32_t dx = abs((int32_t)actual.x - expected.x);
    int32_t dy = abs((int32_t)actual.y - expected.y);
    int32_t dz = abs((int32_t)actual.z - expected.z);
    if (dx > tol || dy > tol || dz > tol) {
        printf("FAIL [%s]: expected (%d, %d, %d) +/- %d, got (%d, %d, %d)\n",
               label, expected.x, expected.y, expected.z, tol, actual.x,
               actual.y, actual.z);
        assert(dx <= tol && dy <= tol && dz <= tol);
    }
}

static void test_sphere(void) {
    printf("Testing SPHERE...\n");

    Collider s = {.type = SPHERE, .shape.sphere.radius = PX_TO_FP(10)};
    Vector3 pos = {0, 0, 0};

    // Point inside & on surface
    assert(collision_point_in_collider(&s, pos, 0, (Vector3){0, 0, 0}));
    assert(
        collision_point_in_collider(&s, pos, 0, (Vector3){PX_TO_FP(10), 0, 0}));
    assert(!collision_point_in_collider(&s, pos, 0,
                                        (Vector3){PX_TO_FP(11), 0, 0}));

    // Closest point when exterior vs interior
    Vector3 cp_ext =
        collision_closest_point(&s, pos, 0, (Vector3){PX_TO_FP(25), 0, 0});
    assert_vec3_near(cp_ext, (Vector3){PX_TO_FP(10), 0, 0}, 1,
                     "sphere exterior X");

    Vector3 cp_int = collision_closest_point(
        &s, pos, 0, (Vector3){PX_TO_FP(3), PX_TO_FP(4), 0});
    assert_vec3_near(cp_int, (Vector3){PX_TO_FP(3), PX_TO_FP(4), 0}, 0,
                     "sphere interior");
}

static void test_rectangle(void) {
    printf("Testing RECTANGLE...\n");

    Collider r = {
        .type = RECTANGLE,
        .shape.rectangle = {.half_w = PX_TO_FP(10),
                            .half_h = PX_TO_FP(5),
                            .half_d = PX_TO_FP(20)},
    };
    Vector3 pos = {PX_TO_FP(10), PX_TO_FP(10),
                   0}; // X:[0,20], Y:[5,15], Z:[-20,20]

    assert(collision_point_in_collider(
        &r, pos, 0, (Vector3){PX_TO_FP(10), PX_TO_FP(10), 0}));
    assert(collision_point_in_collider(
        &r, pos, 0, (Vector3){PX_TO_FP(20), PX_TO_FP(15), PX_TO_FP(-20)}));
    assert(!collision_point_in_collider(
        &r, pos, 0, (Vector3){PX_TO_FP(21), PX_TO_FP(10), 0}));

    // Corner clamping
    Vector3 cp = collision_closest_point(
        &r, pos, 0, (Vector3){PX_TO_FP(50), PX_TO_FP(-10), PX_TO_FP(30)});
    assert_vec3_near(cp, (Vector3){PX_TO_FP(20), PX_TO_FP(5), PX_TO_FP(20)}, 0,
                     "rect corner");
}

static void test_diamond(void) {
    printf("Testing DIAMOND...\n");

    Collider d = {
        .type = DIAMOND,
        .shape.diamond = {.half_w = PX_TO_FP(10),
                          .half_h = PX_TO_FP(10),
                          .half_d = PX_TO_FP(5)},
    };
    Vector3 pos = {0, 0, 0};

    // Vertices & center are inside
    assert(collision_point_in_collider(&d, pos, 0, (Vector3){0, 0, 0}));
    assert(
        collision_point_in_collider(&d, pos, 0, (Vector3){PX_TO_FP(10), 0, 0}));
    assert(collision_point_in_collider(&d, pos, 0,
                                       (Vector3){0, PX_TO_FP(-10), 0}));

    // Midpoint of slanted edge (5, 5) is inside; (6, 6) is outside (6+6 = 12 >
    // 10)
    assert(collision_point_in_collider(&d, pos, 0,
                                       (Vector3){PX_TO_FP(5), PX_TO_FP(5), 0}));
    assert(!collision_point_in_collider(
        &d, pos, 0, (Vector3){PX_TO_FP(6), PX_TO_FP(6), 0}));

    // Closest point to (10, 10, 0) projects perpendicularly onto (5, 5, 0)
    Vector3 cp = collision_closest_point(
        &d, pos, 0, (Vector3){PX_TO_FP(10), PX_TO_FP(10), 0});
    assert_vec3_near(cp, (Vector3){PX_TO_FP(5), PX_TO_FP(5), 0}, 1,
                     "diamond slanted edge");

    // Negative quadrant projection (-10, -10, 0) -> (-5, -5, 0)
    Vector3 cp_neg = collision_closest_point(
        &d, pos, 0, (Vector3){PX_TO_FP(-10), PX_TO_FP(-10), 0});
    assert_vec3_near(cp_neg, (Vector3){PX_TO_FP(-5), PX_TO_FP(-5), 0}, 1,
                     "diamond neg quadrant");
}

static void test_ramp(void) {
    printf("Testing RAMP (Y+ down, Z+ forward)...\n");

    // Center at (0, 0, 0), half_w = 10, height = 10 (Y: +5 bot to -5 top),
    // length = 20 (Z: -10 to +10)
    Collider ramp = {
        .type = RAMP,
        .shape.ramp = {.half_w = PX_TO_FP(10),
                       .height = PX_TO_FP(10),
                       .length = PX_TO_FP(20)},
    };
    Vector3 pos = {0, 0, 0};

    // Front-bottom toe (z = -10, y = +5) -> inside
    assert(collision_point_in_collider(
        &ramp, pos, 0, (Vector3){0, PX_TO_FP(5), PX_TO_FP(-10)}));

    // Midpoint along Z (z = 0): slope surface is at y = 0.
    // y = +2 (below slope) -> inside; y = -2 (above slope in air) -> outside
    assert(collision_point_in_collider(&ramp, pos, 0,
                                       (Vector3){0, PX_TO_FP(2), 0}));
    assert(!collision_point_in_collider(&ramp, pos, 0,
                                        (Vector3){0, PX_TO_FP(-2), 0}));

    // Back peak (z = +10, y = -5) -> inside
    assert(collision_point_in_collider(
        &ramp, pos, 0, (Vector3){0, PX_TO_FP(-5), PX_TO_FP(10)}));

    // Closest point to a point directly above the front toe (0, -5, -10) should
    // land on the slope
    Vector3 cp_above = collision_closest_point(
        &ramp, pos, 0, (Vector3){0, PX_TO_FP(-5), PX_TO_FP(-10)});
    // Slope goes from (z=-10, y=+5) to (z=+10, y=-5): vector is (20, -10).
    // Point (z=-10, y=-5) has delta (0, -10). Dot = 100, len_sq = 500 -> t =
    // 0.2 -> z = -6, y = +3
    assert_vec3_near(cp_above, (Vector3){0, PX_TO_FP(3), PX_TO_FP(-6)}, 1,
                     "ramp slope projection");
}

static void test_pairwise_collisions(void) {
    printf("Testing pairwise convex collisions...\n");

    Collider sphere = {.type = SPHERE, .shape.sphere.radius = PX_TO_FP(6)};
    Collider box = {
        .type = RECTANGLE,
        .shape.rectangle = {.half_w = PX_TO_FP(10),
                            .half_h = PX_TO_FP(10),
                            .half_d = PX_TO_FP(10)},
    };
    Collider diamond = {
        .type = DIAMOND,
        .shape.diamond = {.half_w = PX_TO_FP(10),
                          .half_h = PX_TO_FP(10),
                          .half_d = PX_TO_FP(10)},
    };
    Collider ramp = {
        .type = RAMP,
        .shape.ramp = {.half_w = PX_TO_FP(10),
                       .height = PX_TO_FP(10),
                       .length = PX_TO_FP(20)},
    };

    // 1. Sphere vs Box (diagonal corner overlap)
    // Box corner is at (10, 10, 0). Sphere at (14, 14, 0) has dist sqrt(32)
    // ~= 5.65 < 6 -> HIT
    assert(collision_check(&sphere, (Vector3){PX_TO_FP(14), PX_TO_FP(14), 0}, 0,
                           &box, (Vector3){0, 0, 0}, 0)
               .hit);
    // Sphere at (15, 15, 0) has dist sqrt(50) ~= 7.07 > 6 -> MISS
    assert(!collision_check(&sphere, (Vector3){PX_TO_FP(15), PX_TO_FP(15), 0},
                            0, &box, (Vector3){0, 0, 0}, 0)
                .hit);

    // 2. Sphere vs Diamond (grazing slanted face)
    // Diamond edge midpoint is (5, 5, 0). Sphere at (9, 9, 0) is dist sqrt(32)
    // ~= 5.65 < 6 -> HIT
    assert(collision_check(&sphere, (Vector3){PX_TO_FP(9), PX_TO_FP(9), 0}, 0,
                           &diamond, (Vector3){0, 0, 0}, 0)
               .hit);
    // Sphere at (10, 10, 0) is dist sqrt(50) ~= 7.07 > 6 -> MISS
    assert(!collision_check(&sphere, (Vector3){PX_TO_FP(10), PX_TO_FP(10), 0},
                            0, &diamond, (Vector3){0, 0, 0}, 0)
                .hit);

    // 3. Sphere rolling on Ramp slope
    // At z = 0, ramp surface is y = 0. Sphere with r = 6 at y = -5 overlaps by
    // 1 px -> HIT
    assert(collision_check(&sphere, (Vector3){0, PX_TO_FP(-5), 0}, 0, &ramp,
                           (Vector3){0, 0, 0}, 0)
               .hit);
    // Sphere at y = -7 is 1 px above the slope -> MISS
    assert(!collision_check(&sphere, (Vector3){0, PX_TO_FP(-7), 0}, 0, &ramp,
                            (Vector3){0, 0, 0}, 0)
                .hit);

    // 4. Box vs Box (offset diagonal overlap)
    assert(collision_check(&box, (Vector3){0, 0, 0}, 0, &box,
                           (Vector3){PX_TO_FP(18), PX_TO_FP(15), 0}, 0)
               .hit);
    assert(!collision_check(&box, (Vector3){0, 0, 0}, 0, &box,
                            (Vector3){PX_TO_FP(21), 0, 0}, 0)
                .hit);
}

// I DID NOT WRITE THIS TESTER BECAUSE I DID NOT WANT TO DO ANY MORE FUCKING
// MATH :(
int main(void) {
    test_sphere();
    test_rectangle();
    test_diamond();
    test_ramp();
    test_pairwise_collisions();

    printf("\nAll collision tests passed!\n");
    return 0;
}
