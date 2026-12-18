#include "terrain.h"

static uint16_t course_position(uint16_t phase, int32_t z) {
    return (uint16_t)((int32_t)phase + z);
}

static uint16_t local_position(uint16_t phase, int32_t z) {
    return (uint16_t)(course_position(phase, z) & 0x7fffu);
}

TerrainSlice terrain_slice(uint16_t phase, int32_t relative_z) {
    uint16_t position = course_position(phase, relative_z);
    uint16_t local = (uint16_t)(position & 0x7fffu);
    TerrainSlice slice = {
        .kind = COURSE_FLAT,
        .rise = 0,
        .left = -PX_TO_FP(TERRAIN_HALF_WIDTH),
        .right = PX_TO_FP(TERRAIN_HALF_WIDTH)
    };

    if (local >= TERRAIN_RAMP_START && local < TERRAIN_RAMP_END) {
        slice.kind = COURSE_RAMP;
        slice.rise = (fp6_t)(((int32_t)local - TERRAIN_RAMP_START) *
                          TERRAIN_RAMP_RISE / TERRAIN_RAMP_LENGTH);
    } else if (local >= TERRAIN_RAMP_END && local < TERRAIN_GAP_END) {
        slice.kind = COURSE_GAP;
    } else if (local >= TERRAIN_CUT_START && local < TERRAIN_CUT_END) {
        slice.kind = COURSE_CUT;
        if (position & 0x8000u)
            slice.right = TERRAIN_CUT_EDGE;
        else
            slice.left = -TERRAIN_CUT_EDGE;
    }
    return slice;
}

bool terrain_supports(TerrainSlice slice, fp6_t x) {
    return slice.kind != COURSE_GAP && x >= slice.left && x <= slice.right;
}

/* First ramp whose end is ahead of the query point. */
int32_t terrain_next_ramp(uint16_t phase, int32_t from_z) {
    uint16_t local = local_position(phase, from_z);
    int32_t start = from_z + TERRAIN_RAMP_START - local;
    if (local >= TERRAIN_RAMP_END)
        start += (int32_t)TERRAIN_CYCLE_FP;
    return start;
}
