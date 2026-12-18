/*
 * File:   dfplayer.h
 * Author: ijh
 *
 * Created on December 18, 2026
 *
 * Two DFPlayer Mini MP3 modules at 9600 8N1. One card plays looping music
 * and the other plays sound effects.
 *
 * Both cards use /MP3/0001.mp3 etc. Music tracks must be consecutive.
 * Effects card files 0001, 0002, 0003 are coin, death, level respectively.
 *
 * Pins (28-pin DIP):
 *   RB14 / RP14  (pin 25)  U1TX, output (music player RX)
 *   RB15 / RP15  (pin 26)  U1RX, input  (music player TX)
 *   RB2  / RP2   (pin 6)   U2TX, output (effects player RX)
 *   RB3  / RP3   (pin 7)   U2RX, input  (effects player TX)
 *
 * Peripherals: UART1, UART2 (receive interrupts, effects transmit interrupt).
 * Uses UART1, so do not initialize the debug UART in uart.h.
 */

#ifndef DFPLAYER_H
#define DFPLAYER_H

#include <stdint.h>

#include "game_logic.h"

/**
 * @brief Map both UARTs, then set volume and start the music.
 *
 * Blocks for ~3.3 s while the modules start. Call after init_clock() and
 * before starting the game clock baseline.
 */
void dfplayer_init(void);

/**
 * @brief Send pending requests and handle replies.
 *
 * Call once per frame, including paused frames. UART interrupts keep
 * receiving complete replies during LCD writes.
 *
 * @param elapsed_ms Real elapsed time since the last call.
 */
void dfplayer_service(uint16_t elapsed_ms);

/**
 * @brief Queue a sound effect for the next dfplayer_service().
 *
 * Only one cue waits at a time. Death takes priority over level and coin.
 *
 * @param cue Cue to play, CUE_NONE does nothing.
 */
void dfplayer_effect(GameCue cue);

/**
 * @brief Stop the music until dfplayer_music_restart().
 *
 * Sent by the next dfplayer_service().
 */
void dfplayer_music_stop(void);

/**
 * @brief Play the music again from track 1.
 *
 * Sent by the next dfplayer_service().
 */
void dfplayer_music_restart(void);

/**
 * @brief Pause the music and keep the track position.
 *
 * Ignored after dfplayer_music_stop(). Sent by the next dfplayer_service().
 */
void dfplayer_music_pause(void);

/**
 * @brief Continue the music from the paused position.
 *
 * Ignored after dfplayer_music_stop(). Sent by the next dfplayer_service().
 */
void dfplayer_music_resume(void);

#endif /* DFPLAYER_H */
