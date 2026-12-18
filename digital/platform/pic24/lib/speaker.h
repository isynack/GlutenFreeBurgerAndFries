/*
 * File:   speaker.h
 * Author: ijh
 *
 * Created on December 15, 2026
 *
 * Single-voice tone generator. A Timer3 interrupt computes one sample at
 * AUDIO_SAMPLE_RATE_HZ writing it as the duty cycle of a 62.5 kHz PWM on
 * OC1. An RC low-pass filter and PAM8302 amplifier actually drive the speaker.
 *
 * Pins (28-pin DIP):
 *   RB14 / RP14  (pin 25)  OC1 PWM, output
 *
 * Peripherals: OC1, Timer2 (PWM time base), Timer3 (sample clock),
 *              interrupt priority AUDIO_IRQ_PRIORITY.
 */

#ifndef AUDIO_H
#define AUDIO_H

#include <stdint.h>

#define AUDIO_SAMPLE_RATE_HZ 8000u
#define AUDIO_VOLUME_MAX 127

#ifndef AUDIO_IRQ_PRIORITY
#define AUDIO_IRQ_PRIORITY 6 // highest priority in use
#endif

typedef enum {
    AUDIO_WAVE_OFF,
    AUDIO_WAVE_TRIANGLE,
    AUDIO_WAVE_SQUARE,
    AUDIO_WAVE_NOISE,
} audio_wave_t;

/**
 * @brief Map OC1, start the PWM and the sample interrupt.
 *
 * Output starts silent. Call after init_clock().
 */
void init_speaker(void);

/**
 * @brief Play a tone until the next audio_tone() or audio_silence().
 *
 * @param wave   Waveform, AUDIO_WAVE_OFF stops output.
 * @param hz     Frequency, up to AUDIO_SAMPLE_RATE_HZ / 2.
 * @param volume 0 (silent) to AUDIO_VOLUME_MAX.
 */
void audio_tone(audio_wave_t wave, uint16_t hz, uint8_t volume);

/**
 * @brief Stop the tone.
 */
void audio_silence(void);

#endif /* AUDIO_H */
