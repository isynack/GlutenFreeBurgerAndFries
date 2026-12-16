#include <xc.h>
#include "game_effects.h"

static uint8_t packet[10] = {0x7e, 0xff, 6, 0x12, 0, 0, 0, 0, 0, 0xef};
static uint8_t cursor = 10;
static GameCue waiting;

void effects_reset(void) { waiting = CUE_NONE; }

void effects_request(GameCue cue) {
    if (cue == CUE_DEATH || (cue == CUE_LEVEL && waiting != CUE_DEATH)
        || waiting == CUE_NONE)
        waiting = cue;
}

void effects_service(void) {
    if (cursor == sizeof packet && waiting != CUE_NONE) {
        packet[6] = (uint8_t)waiting;
        uint16_t sum = (uint16_t)(0u - (0xffu + 6u + 0x12u + packet[6]));
        packet[7] = (uint8_t)(sum >> 8);
        packet[8] = (uint8_t)sum;
        cursor = 0;
        waiting = CUE_NONE;
    }
    while (cursor < sizeof packet && !U2STAbits.UTXBF)
        U2TXREG = packet[cursor++];
}
