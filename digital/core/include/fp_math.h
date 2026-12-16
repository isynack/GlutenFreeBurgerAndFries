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

// Binary angle where 65536 = one full turn.
// Wraps automatically on overflow!
#define ANGLE_BITS 16
#define DEG_TO_ANGLE(deg) ((angle_t)((int32_t)(deg) * 65536L / 360))

// Sine table resolution: steps per full turn (top 8 bits of an angle_t)
#define FP_SIN_STEPS 256
#define FP_SIN_SHIFT (ANGLE_BITS - 8)

typedef int16_t fp6_t; // Q10.6 fixed point (64 subpixels = 1 pixel)

typedef int32_t fp6_pro_t; // Q26.6 fixed point (64 subpixels = 1 pixel, 32-bit
                           // intermediate for multiplication)

typedef int16_t q14_t; // Q1.14 fixed point (16384 = 1.0)

typedef uint16_t angle_t; // Binary angle (65536 = 360 degrees)

// 3D vector
typedef struct {
    fp6_t x, y, z;
} Vector3;

// 3D vector with 32-bit intermediate for multiplication
typedef struct {
    fp6_pro_t x, y, z;
} Vector3Pro;

// 2D vector
typedef struct {
    fp6_t x, y;
} Vector2;

// 2D vector with 32-bit intermediate for multiplication
typedef struct {
    fp6_pro_t x, y;
} Vector2Pro;

// SCALAR MATH

// Fixed-point multiplication
static inline fp6_t fp6_mul(fp6_t a, fp6_t b) {
    return (fp6_t)(((int32_t)a * b) >> FP_SHIFT);
}

// Fixed-point multiplication with Q1.14 scalar
static inline fp6_t fp6_mul_q14(fp6_t a, q14_t b) {
    return (fp6_t)(((int32_t)a * b) >> Q14_SHIFT);
}

// Fixed-point division
static inline fp6_t fp6_div(fp6_t num, fp6_t denom) {
    return (fp6_t)(((int32_t)num << FP_SHIFT) / denom);
}

static inline fp6_t fp6_abs(fp6_t a) { return (a < 0) ? (fp6_t)(-a) : a; }

static inline fp6_t fp6_min(fp6_t a, fp6_t b) { return (a < b) ? a : b; }

static inline fp6_t fp6_max(fp6_t a, fp6_t b) { return (a > b) ? a : b; }

static inline fp6_t fp6_clamp(fp6_t val, fp6_t min_v, fp6_t max_v) {
    return fp6_max(min_v, fp6_min(val, max_v));
}

// Integer square root, floor(sqrt(n))
static inline uint16_t fp_isqrt32(uint32_t n) {
    uint32_t rem = n;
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
    return (uint16_t)root;
}

static inline fp6_t fp6_sqrt_pro(fp6_pro_t n) {
    if (n <= 0) {
        return 0;
    }
    return (fp6_t)fp_isqrt32((uint32_t)n);
}

static inline fp6_pro_t fp6_abs_pro(fp6_pro_t v) { return (v < 0) ? -v : v; }

// TRIGONOMETRY (FP_SIN_STEPS steps per turn)

// Sine of a binary angle in Q1.14
q14_t fp_sin(angle_t theta);

// Cosine of a binary angle in Q1.14
static inline q14_t fp_cos(angle_t theta) {
    return fp_sin((angle_t)(theta + DEG_TO_ANGLE(90)));
}

// Arcsine of a Q1.14 value, -90 to +90 degrees as a binary angle
angle_t fp_asin(q14_t s);

// VECTOR MATH

// VECTOR 2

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

Vector2 fp6_rotate_vector_2d(Vector2 v, angle_t theta);

static inline Vector2 vec2_clamp(Vector2 val, Vector2 min_v, Vector2 max_v) {
    return (Vector2){
        .x = fp6_clamp(val.x, min_v.x, max_v.x),
        .y = fp6_clamp(val.y, min_v.y, max_v.y),
    };
}

// Vector2 Pro

static inline Vector2Pro vec2_to_pro(Vector2 v) {
    return (Vector2Pro){.x = v.x, .y = v.y};
}

typedef struct {
    Vector2 res;   // resulting vector after demotion
    bool overflow; // true if any component of the result is outside the range
                   // of fp6_t
} DemoteVector2;

// checks if the components of a Vector2Pro are within the range of fp6_t
static inline bool vec2_overflow_check(Vector2Pro v) {
    return (v.x < INT16_MIN || v.x > INT16_MAX || v.y < INT16_MIN ||
            v.y > INT16_MAX);
}

// Demotes a Vector2Pro to Vector2, checking for overflow
static inline DemoteVector2 vec2_from_pro(Vector2Pro v) {
    // Check for overflow before demoting
    bool overflow = vec2_overflow_check(v);
    Vector2 res = {.x = (fp6_t)v.x, .y = (fp6_t)v.y};
    return (DemoteVector2){.res = res, .overflow = overflow};
}

// subtract two Vector2s and return a Vector2Pro (overflow-safe)
static inline Vector2Pro vec2_sub_pro(Vector2 a, Vector2 b) {
    return (Vector2Pro){
        .x = (fp6_pro_t)a.x - b.x,
        .y = (fp6_pro_t)a.y - b.y,
    };
}

// Scale vector2 by a fixed-point scalar, returning a Vector2Pro
static inline Vector2Pro vec2_scale_pro(Vector2 a, fp6_t b) {
    return (Vector2Pro){
        .x = (fp6_pro_t)a.x * b,
        .y = (fp6_pro_t)a.y * b,
    };
}

// Divide vector2Pro by a fixed-point scalar, returning a Vector2
static inline DemoteVector2 vec2_div_pro(Vector2Pro a, fp6_t denom) {
    Vector2Pro q = {.x = a.x / denom, .y = a.y / denom};
    return vec2_from_pro(q);
}

// Shift vector2Pro right by a number of bits, returning a Vector2
static inline DemoteVector2 vec2_shr_pro(Vector2Pro a, uint8_t shift) {
    Vector2Pro s = {.x = a.x >> shift, .y = a.y >> shift};
    return vec2_from_pro(s);
}

// Vector3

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

static inline bool vec3_is_zero(Vector3 vec) {
    return (vec.x == 0 && vec.y == 0 && vec.z == 0);
}

static inline Vector3 vec3_rotate_z(Vector3 v, angle_t theta) {
    if (theta == 0) {
        return v;
    }
    Vector2 xy = fp6_rotate_vector_2d((Vector2){v.x, v.y}, theta);
    return (Vector3){.x = xy.x, .y = xy.y, .z = v.z};
}

static inline Vector3 vec3_clamp(Vector3 val, Vector3 min_v, Vector3 max_v) {
    return (Vector3){
        .x = fp6_clamp(val.x, min_v.x, max_v.x),
        .y = fp6_clamp(val.y, min_v.y, max_v.y),
        .z = fp6_clamp(val.z, min_v.z, max_v.z),
    };
}

static inline fp6_pro_t vec3_dot(Vector3 a, Vector3 b) {
    return (fp6_pro_t)a.x * b.x + (fp6_pro_t)a.y * b.y + (fp6_pro_t)a.z * b.z;
}

static inline Vector3 vec3_project(Vector3 v, Vector3 onto) {
    fp6_pro_t denom = vec3_dist_sq(onto); // onto . onto (in Q20.12)
    if (denom == 0) {
        return (Vector3){0, 0, 0};
    }

    fp6_pro_t dot = vec3_dot(v, onto); // v . onto (in Q20.12)

    // need to compute in 64-bit to avoid overflow
    return (Vector3){
        .x = (fp6_t)(((int64_t)dot * onto.x) / denom),
        .y = (fp6_t)(((int64_t)dot * onto.y) / denom),
        .z = (fp6_t)(((int64_t)dot * onto.z) / denom),
    };
}

// Vector3 Pro

static inline Vector3Pro vec3_to_pro(Vector3 v) {
    return (Vector3Pro){.x = v.x, .y = v.y, .z = v.z};
}

typedef struct {
    Vector3 res;   // resulting vector after demotion
    bool overflow; // true if any component of the result is outside the range
                   // of fp6_t
} DemoteVector3;

static inline bool vec3_overflow_check(Vector3Pro v) {
    return (v.x < INT16_MIN || v.x > INT16_MAX || v.y < INT16_MIN ||
            v.y > INT16_MAX || v.z < INT16_MIN || v.z > INT16_MAX);
}

static inline DemoteVector3 vec3_from_pro(Vector3Pro v) {
    // Check for overflow before demoting
    bool overflow = vec3_overflow_check(v);
    Vector3 res = {.x = (fp6_t)v.x, .y = (fp6_t)v.y, .z = (fp6_t)v.z};
    return (DemoteVector3){.res = res, .overflow = overflow};
}

// Overflow-safe delta (great when subtracting points > 511 px apart)
static inline Vector3Pro vec3_sub_pro(Vector3 a, Vector3 b) {
    return (Vector3Pro){
        .x = (fp6_pro_t)a.x - b.x,
        .y = (fp6_pro_t)a.y - b.y,
        .z = (fp6_pro_t)a.z - b.z,
    };
}

// Scale vector3 by a fixed-point scalar, returning a Vector3Pro
static inline Vector3Pro vec3_scale_pro(Vector3 a, fp6_t b) {
    return (Vector3Pro){
        .x = (fp6_pro_t)a.x * b,
        .y = (fp6_pro_t)a.y * b,
        .z = (fp6_pro_t)a.z * b,
    };
}

// Q14 rotation scale: Q10.6 * Q1.14 >> 14 -> Q10.6
static inline Vector3 vec3_scale_q14(Vector3 a, q14_t b) {
    return (Vector3){
        .x = fp6_mul_q14(a.x, b),
        .y = fp6_mul_q14(a.y, b),
        .z = fp6_mul_q14(a.z, b),
    };
}

// Divide vector3Pro by a fixed-point scalar, returning a Vector3
static inline DemoteVector3 vec3_div_pro(Vector3Pro a, fp6_t denom) {
    Vector3Pro q = {.x = a.x / denom, .y = a.y / denom, .z = a.z / denom};
    return vec3_from_pro(q);
}

// Shift vector3Pro right by a number of bits, returning a Vector3
static inline DemoteVector3 vec3_shr_pro(Vector3Pro a, uint8_t shift) {
    Vector3Pro s = {.x = a.x >> shift, .y = a.y >> shift, .z = a.z >> shift};
    return vec3_from_pro(s);
}

#endif // FP_MATH_H
