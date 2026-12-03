
#include "fp_math.h"

static const int16_t SIN_Q14[65] = {
    0,     402,   804,   1205,  1606,  2006,  2404,  2801,  3196,  3590,  3981,
    4370,  4756,  5139,  5520,  5897,  6270,  6639,  7005,  7366,  7723,  8076,
    8423,  8765,  9102,  9434,  9760,  10080, 10394, 10702, 11003, 11297, 11585,
    11866, 12140, 12406, 12665, 12916, 13160, 13395, 13623, 13842, 14053, 14256,
    14449, 14635, 14811, 14978, 15137, 15286, 15426, 15557, 15679, 15791, 15893,
    15986, 16069, 16143, 16207, 16261, 16305, 16340, 16364, 16379, 16384};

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

void fp_sincos(fp6_t theta_fp, q14_t *out_sin, q14_t *out_cos) {
    // Normalize theta_fp to [0, DEG_TO_FP(360))
    int32_t norm = theta_fp % DEG_TO_FP(360);
    if (norm < 0) {
        norm += DEG_TO_FP(360);
    }

    // Map [0, 23040) -> [0, 255]
    uint8_t idx = (uint8_t)((norm * 256) / DEG_TO_FP(360));
    *out_sin = sin_from_idx(idx);
    *out_cos = sin_from_idx((uint8_t)(idx + 64u)); // cos(x) = sin(x + 90 deg)
}
