/*
 * File:   audio.c
 * Author: ijh
 *
 * Created on December 15, 2026
 */

#include "speaker.h"
#include "clock.h"
#include "pps.h"
#include "xc.h"

/* Pin configurations */
#define PWM_TRIS TRISBbits.TRISB14
#define PWM_PCFG AD1PCFGbits.PCFG10 // RB14 is also AN10

/* PWM on Timer2, 8-bit duty, FCY / 256 = 62.5 kHz */
#define PWM_STEPS 256u
#define PWM_MID (PWM_STEPS / 2) // 50% duty, zero output
#define OCM_PWM 0b110           // PWM mode, fault pin disabled
#define OCTSEL_TIMER2 0         // OC1 time base is Timer2

/* Sample clock on Timer3, 1:1 prescaler */
#define SAMPLE_PERIOD (FCY / AUDIO_SAMPLE_RATE_HZ) // 2000 Tcy at 8 kHz

/* Waveforms */
#define PHASE_HALF 0x8000u // half of the 16-bit phase accumulator
#define LFSR_SEED 0xACE1u  // any non-zero value
#define LFSR_TAPS 0xB400u  // Galois LFSR taps 16, 14, 13, 11 (maximal length)
#define SAMPLE_PEAK 127    // samples are -127 to +127

static volatile uint16_t g_phase_inc; // phase step per sample, sets the pitch
static volatile uint8_t g_volume;
static volatile uint8_t g_wave;

/* Sample interrupt */

/* Compute one sample (no flash tables, so no PSV needed) */
void __attribute__((interrupt, no_auto_psv)) _T3Interrupt(void) {
    static uint16_t phase;
    static uint16_t lfsr = LFSR_SEED;
    int16_t s;
    uint8_t p;

    switch (g_wave) {
    case AUDIO_WAVE_TRIANGLE:
        p = (uint8_t)(phase >> 8); // top 8 bits of phase, 0-255 per period
        s = (p < 128) ? (int16_t)((int16_t)p * 2 - 128)
                      : (int16_t)((int16_t)(255 - p) * 2 - 128);
        break;
    case AUDIO_WAVE_SQUARE:
        s = (phase & PHASE_HALF) ? SAMPLE_PEAK : -SAMPLE_PEAK;
        break;
    case AUDIO_WAVE_NOISE:
        // shift right, XOR the taps if the shifted-out bit was 1
        lfsr = (uint16_t)((lfsr >> 1) ^ (-(lfsr & 1u) & LFSR_TAPS));
        s = (int8_t)(lfsr & 0xFF);
        break;
    default:
        s = 0;
        break;
    }
    phase = (uint16_t)(phase + g_phase_inc);

    // scale by volume / 128, offset to the PWM midpoint (1-254)
    OC1RS = (uint16_t)(PWM_MID + ((s * (int16_t)g_volume) >> 7));

    IFS0bits.T3IF = 0;
}

/* Public API */

void init_speaker(void) {
    PWM_PCFG = 1; // digital
    PWM_TRIS = 0; // output

    pps_unlock();
    RPOR7bits.RP14R = PPS_OUT_OC1; // RP14 is OC1
    pps_lock();

    // Timer2: PWM time base
    T2CON = 0;
    TMR2 = 0;
    PR2 = PWM_STEPS - 1;

    OC1CON = 0;
    OC1R = PWM_MID; // duty for the first period
    OC1RS = PWM_MID;
    OC1CONbits.OCTSEL = OCTSEL_TIMER2;
    OC1CONbits.OCM = OCM_PWM;
    T2CONbits.TON = 1;

    // Timer3: sample interrupt
    g_wave = AUDIO_WAVE_OFF;
    T3CON = 0;
    TMR3 = 0;
    PR3 = (uint16_t)(SAMPLE_PERIOD - 1);
    IPC2bits.T3IP = AUDIO_IRQ_PRIORITY;
    IFS0bits.T3IF = 0;
    IEC0bits.T3IE = 1;
    T3CONbits.TON = 1;
}

void audio_tone(audio_wave_t wave, uint16_t hz, uint8_t volume) {
    if (volume > AUDIO_VOLUME_MAX)
        volume = AUDIO_VOLUME_MAX;

    g_phase_inc = (uint16_t)(((uint32_t)hz << 16) / AUDIO_SAMPLE_RATE_HZ);
    g_volume = volume;
    g_wave = (uint8_t)wave; // set last, after pitch and volume
}

void audio_silence(void) { g_wave = AUDIO_WAVE_OFF; }
