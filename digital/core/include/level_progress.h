#ifndef LEVEL_PROGRESS_H
#define LEVEL_PROGRESS_H

#include <stdbool.h>
#include <stdint.h>

/* One level lasts 20 seconds of active simulation time. */
#define LEVEL_TICK_MS 16u
#define LEVEL_TICKS (20000u / LEVEL_TICK_MS)
#define LEVEL_BASE_SPEED 64  /* Q10.6 units per physics tick */
#define LEVEL_MAX_SPEED 192
#define LEVEL_SPEED_STEP 8

typedef struct {
    uint16_t level;
    uint16_t ticks;
    int16_t speed;
} LevelProgress;

static inline void level_reset(LevelProgress *state) {
    state->level = 1;
    state->ticks = 0;
    state->speed = LEVEL_BASE_SPEED;
}

/* True only on the tick that starts a new level. */
static inline bool level_tick(LevelProgress *state) {
    if (++state->ticks < LEVEL_TICKS)
        return false;
    state->ticks = 0;
    if (state->level == UINT16_MAX)
        return false;
    ++state->level;
    if (state->level % 3u == 0 && state->speed < LEVEL_MAX_SPEED)
        state->speed = (int16_t)(state->speed + LEVEL_SPEED_STEP);
    return true;
}

#endif
