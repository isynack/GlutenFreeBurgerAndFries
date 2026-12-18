#ifndef DFPLAYER_H
#define DFPLAYER_H
#include "game_logic.h"

/* PIC24FJ64GA002, 16 MIPS. UART1 pins 25 TX / 26 RX play music.
 * UART2 pins 6 TX / 7 RX play effects. Do not initialize debug UART.
 * Both cards use /MP3/0001.mp3 etc. Music tracks must be consecutive.
 * Call once before starting the game clock baseline. */
void dfplayer_init(void);

/* Call once per frame, including paused frames, with real elapsed ms.
 * UART interrupts keep receiving complete replies during LCD writes. */
void dfplayer_service(uint16_t elapsed_ms);

/* Queue a foreground request. Death takes priority over level and coin.
 * Effects card files 0001, 0002, 0003 are coin, death, level respectively. */
void dfplayer_effect(GameCue cue);
#endif
