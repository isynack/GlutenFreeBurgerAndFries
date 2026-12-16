
#include "fp_math.h"

static const int16_t SIN_Q14[65] = {
    0,     402,   804,   1205,  1606,  2006,  2404,  2801,  3196,  3590,  3981,
    4370,  4756,  5139,  5520,  5897,  6270,  6639,  7005,  7366,  7723,  8076,
    8423,  8765,  9102,  9434,  9760,  10080, 10394, 10702, 11003, 11297, 11585,
    11866, 12140, 12406, 12665, 12916, 13160, 13395, 13623, 13842, 14053, 14256,
    14449, 14635, 14811, 14978, 15137, 15286, 15426, 15557, 15679, 15791, 15893,
    15986, 16069, 16143, 16207, 16261, 16305, 16340, 16364, 16379, 16384};

#define SIN_QUARTER 64u // table entries per quarter turn

static int16_t sin_from_idx(uint8_t idx) {
    // idx is in [0, 255] representing [0, 360) degrees
    uint8_t quadrant = (uint8_t)(idx >> 6);
    uint8_t offset = (uint8_t)(idx & 63u);

    switch (quadrant) {
    case 0:
        return SIN_Q14[offset];
    case 1:
        return SIN_Q14[64u - offset];
    case 2:
        return (int16_t)(-SIN_Q14[offset]);
    default:
        return (int16_t)(-SIN_Q14[64u - offset]);
    }
}

q14_t fp_sin(angle_t theta) {
    // Top 8 bits of the angle index the table, no wrap or division needed
    return sin_from_idx((uint8_t)(theta >> FP_SIN_SHIFT));
}

angle_t fp_asin(q14_t s) {
    bool negative = s < 0;
    int16_t target = negative ? (int16_t)-s : s;
    uint8_t low = 0, high = SIN_QUARTER;

    // Binary search for the last table entry at or below target
    while (low < high) {
        uint8_t mid = (uint8_t)((low + high + 1u) >> 1);
        if (SIN_Q14[mid] <= target) {
            low = mid;
        } else {
            high = (uint8_t)(mid - 1u);
        }
    }

    angle_t angle = (angle_t)((uint16_t)low << FP_SIN_SHIFT);
    return negative ? (angle_t)-angle : angle;
}

Vector2 fp6_rotate_vector_2d(Vector2 v, angle_t theta) {
    if (theta == 0) {
        return v;
    }

    q14_t s = fp_sin(theta);
    q14_t c = fp_cos(theta);

    // Standard 2D rotation matrix (thanks dynamics class)
    // x' = x * cos(theta) - y * sin(theta)
    // y' = x * sin(theta) + y * cos(theta)
    Vector2 out;
    out.x = (fp6_t)(fp6_mul_q14(v.x, c) - fp6_mul_q14(v.y, s));
    out.y = (fp6_t)(fp6_mul_q14(v.x, s) + fp6_mul_q14(v.y, c));
    return out;
}
