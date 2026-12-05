#ifndef FP_MATH_H
#define FP_MATH_H

#include <stdbool.h>
#include <stdint.h>

#define FP_SHIFT 6
#define FP_SCALE (1 << FP_SHIFT) // 64 sub-pixels = 1 pixel

// Q1.14 format: 1 sign bit, 1 integer bit, 14 fractional bits (1.0 = 16384)
#define Q14_SHIFT 14
#define Q14_ONE (1 << Q14_SHIFT)

#define PX_TO_FP(px) ((int16_t)((px) * FP_SCALE))
#define FP_TO_PX(fp) ((int16_t)((fp) >> FP_SHIFT))
#define DEG_TO_FP(deg) ((int16_t)((deg) * FP_SCALE))
#define FP_TO_DEG(fp) ((int16_t)((fp) >> FP_SHIFT))

#define FP_DEG_360 DEG_TO_FP(360) // 23040

typedef int16_t fp6_t; // Q10.6 fixed point (64 subpixels = 1 pixel)

typedef int32_t fp6_pro_t; // Q26.6 fixed point (64 subpixels = 1 pixel, 32-bit
                           // intermediate for multiplication)

typedef int16_t q14_t; // Q1.14 fixed point (16384 = 1.0)

// 3D vector
typedef struct {
    fp6_t x, y, z;
} Vector3;

// 2D vector
typedef struct {
    fp6_t x, y;
} Vector2;

static inline fp6_t fp6_mul(fp6_t a, fp6_t b) {
    return (fp6_t)(((int32_t)a * b) >> FP_SHIFT);
}

static inline fp6_t fp6_mul_q14(fp6_t a, q14_t b) {
    return (fp6_t)(((int32_t)a * b) >> Q14_SHIFT);
}

static inline fp6_t fp6_div(fp6_t num, fp6_t denom) {
    return (fp6_t)(((int32_t)num << FP_SHIFT) / denom);
}

static inline fp6_t fp6_abs(fp6_t a) { return (a < 0) ? (fp6_t)(-a) : a; }

static inline fp6_t fp6_min(fp6_t a, fp6_t b) { return (a < b) ? a : b; }

static inline fp6_t fp6_max(fp6_t a, fp6_t b) { return (a > b) ? a : b; }

static inline fp6_t fp6_clamp(fp6_t val, fp6_t min_v, fp6_t max_v) {
    return fp6_max(min_v, fp6_min(val, max_v));
}

static inline fp6_pro_t fp6_dist_sq_2d_delta(fp6_t dx, fp6_t dy) {
    return (fp6_pro_t)(((int32_t)dx * dx + (int32_t)dy * dy) >> FP_SHIFT);
}

// Just in case
static inline fp6_pro_t fp6_dist_sq_2d(fp6_t x1, fp6_t y1, fp6_t x2, fp6_t y2) {
    fp6_t dx = (fp6_t)(x2 - x1);
    fp6_t dy = (fp6_t)(y2 - y1);
    return fp6_dist_sq_2d_delta(dx, dy);
}

static inline fp6_t fp6_angle_wrap(fp6_t theta) {
    fp6_t wrapped = theta % FP_DEG_360;
    if (wrapped < 0) {
        wrapped += FP_DEG_360;
    }
    return wrapped;
}

static inline fp6_t fp6_sqrt_pro(fp6_pro_t n) {
    if (n <= 0) {
        return 0;
    }
    uint32_t rem = (uint32_t)n;
    uint32_t root = 0;
    uint32_t bit = 1uL << 30;

    while (bit > rem) {
        bit >>= 2;
    }
    while (bit != 0) {
        if (rem >= root + bit) {
            rem -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
        bit >>= 2;
    }
    return (fp6_t)root;
}

static inline fp6_pro_t abs_pro(fp6_pro_t v) { return (v < 0) ? -v : v; }

static inline Vector3 vec3_add(Vector3 a, Vector3 b) {
    return (Vector3){.x = a.x + b.x, .y = a.y + b.y, .z = a.z + b.z};
}

static inline Vector3 vec3_subtract(Vector3 a, Vector3 b) {
    return (Vector3){.x = a.x - b.x, .y = a.y - b.y, .z = a.z - b.z};
}

static inline Vector3 vec3_abs(Vector3 vec) {
    return (Vector3){
        .x = fp6_abs(vec.x), .y = fp6_abs(vec.y), .z = fp6_abs(vec.z)};
}

static inline fp6_pro_t vec3_dist_sq(Vector3 delta) {
    fp6_pro_t dx = (fp6_pro_t)delta.x;
    fp6_pro_t dy = (fp6_pro_t)delta.y;
    fp6_pro_t dz = (fp6_pro_t)delta.z;
    return dx * dx + dy * dy + dz * dz;
}

// static inline fp6_pro_t vec3_dist_sq(Vector3 from, Vector3 to) {
//     Vector3 delta = vec3_subtract(to, from);
//     return vec3_dist_sq_delta(delta);
// }

static inline bool vec3_is_zero(Vector3 vec) {
    return (vec.x == 0 && vec.y == 0 && vec.z == 0);
}

static inline Vector2 vec2_add(Vector2 a, Vector2 b) {
    return (Vector2){.x = a.x + b.x, .y = a.y + b.y};
}

static inline Vector2 vec2_subtract(Vector2 a, Vector2 b) {
    return (Vector2){.x = a.x - b.x, .y = a.y - b.y};
}

static inline Vector2 vec2_abs(Vector2 vec) {
    return (Vector2){.x = fp6_abs(vec.x), .y = fp6_abs(vec.y)};
}

static inline bool vec2_is_zero(Vector2 vec) {
    return (vec.x == 0 && vec.y == 0);
}

static inline fp6_pro_t vec2_dot(Vector2 a, Vector2 b) {
    return (fp6_pro_t)a.x * b.x + (fp6_pro_t)a.y * b.y;
}

static inline fp6_pro_t vec2_dist_sq(Vector2 delta) {
    fp6_pro_t dx = (fp6_pro_t)delta.x;
    fp6_pro_t dy = (fp6_pro_t)delta.y;
    return dx * dx + dy * dy;
}

void fp_sincos(fp6_t theta_fp, q14_t *out_sin, q14_t *out_cos);

Vector2 fp6_rotate_vector_2d(Vector2 v, fp6_t theta);

#endif // FP_MATH_H
