#ifndef GAME_EFFECTS_H
#define GAME_EFFECTS_H
#include "../../core/include/game_logic.h"

/* UART2 must already be mapped and running at 9600 baud. Call from main,
 * never an ISR. Finish any packet in flight before starting another. */
void effects_request(GameCue cue);
void effects_service(void);
void effects_reset(void);
#endif
