#ifndef AUDIO_H
#define AUDIO_H

#include <stdint.h>
#include "game_logic.h"

enum {
    SOUND_NONE,
    SFX_GROUND,
    SFX_LOSE,
    SFX_LEVEL,
    SFX_COIN
};

/* The cue value is the numbered file on the effects card. */
void platform_play_cue(GameCue cue);
static inline uint8_t cue_sound(GameCue cue) {
    switch (cue) {
    case CUE_COIN: return SFX_COIN;
    case CUE_DEATH: return SFX_LOSE;
    case CUE_LEVEL: return SFX_LEVEL;
    default: return SOUND_NONE;
    }
}

void sound_play(uint8_t sound_id);

#endif
