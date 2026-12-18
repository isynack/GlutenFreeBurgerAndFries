#ifndef TERRAIN_H
#define TERRAIN_H

#include "fp_math.h"

#define TERRAIN_HALF_WIDTH 24
#define TERRAIN_CYCLE_FP 32768UL
#define TERRAIN_RAMP_HALF PX_TO_FP(8)
#define TERRAIN_RAMP_START PX_TO_FP(160)
#define TERRAIN_RAMP_LENGTH PX_TO_FP(32)
#define TERRAIN_RAMP_RISE PX_TO_FP(8)
#define TERRAIN_RAMP_END (TERRAIN_RAMP_START + TERRAIN_RAMP_LENGTH)
#define TERRAIN_GAP_END PX_TO_FP(224)
#define TERRAIN_CUT_START PX_TO_FP(352)
#define TERRAIN_CUT_END PX_TO_FP(384)
#define TERRAIN_CUT_EDGE PX_TO_FP(8)
#define TERRAIN_VIEW_LIMIT PX_TO_FP(320)

typedef enum {
    COURSE_FLAT,
    COURSE_RAMP,
    COURSE_GAP,
    COURSE_CUT
} TerrainKind;

typedef struct {
    TerrainKind kind;
    fp6_t rise;
    fp6_t left, right;
} TerrainSlice;

TerrainSlice terrain_slice(uint16_t phase, int32_t relative_z);
bool terrain_supports(TerrainSlice slice, fp6_t x);
int32_t terrain_next_ramp(uint16_t phase, int32_t from_z);

#endif
