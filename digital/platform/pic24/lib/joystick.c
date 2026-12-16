/*
 * File:   joystick.c
 * Author: ijh
 *
 * Created on December 16, 2026
 */

#include "joystick.h"
#include "xc.h"

/* Pin configurations */
#define X_AN 0 // AN0
#define X_PCFG AD1PCFGbits.PCFG0
#define X_TRIS TRISAbits.TRISA0
#define Y_AN 1 // AN1
#define Y_PCFG AD1PCFGbits.PCFG1
#define Y_TRIS TRISAbits.TRISA1

/* ADC configuration */
#define ADC_SSRC_AUTO 0b111 // auto-convert after sampling
#define ADC_SAMC 15         // 15 TAD sampling
#define ADC_ADCS 1          // TAD = 2 Tcy = 125 ns (min 75 ns)
#define ADC_SMPI_2 1        // AD1IF after every 2 conversions
#define SCAN_INPUTS ((1u << X_AN) | (1u << Y_AN))
#define X_BUF ADC1BUF0 // scan fills the buffers in AN order
#define Y_BUF ADC1BUF1

#define CAL_SAMPLES 32 // scans averaged for the center

static uint16_t g_center_x = JOYSTICK_FULL_SCALE / 2;
static uint16_t g_center_y = JOYSTICK_FULL_SCALE / 2;
static uint16_t g_raw_x, g_raw_y;

/* Wait for the next X/Y scan to finish */
static void wait_scan(void) {
    IFS0bits.AD1IF = 0;
    while (!IFS0bits.AD1IF)
        ;
}

/* Zero offsets inside the deadzone */
static int16_t apply_deadzone(int16_t v) {
    if (v > -JOYSTICK_DEADZONE && v < JOYSTICK_DEADZONE)
        return 0;
    return v;
}

void init_joystick(void) {
    X_PCFG = 0; // analog
    Y_PCFG = 0;
    X_TRIS = 1; // input
    Y_TRIS = 1;

    AD1CON1 = 0; // ADC off during configuration
    AD1CON1bits.SSRC = ADC_SSRC_AUTO;
    AD1CON1bits.ASAM = 1; // sample continuously
    AD1CON2 = 0;
    AD1CON2bits.CSCNA = 1; // scan the inputs in AD1CSSL
    AD1CON2bits.SMPI = ADC_SMPI_2;
    AD1CON3 = 0;
    AD1CON3bits.SAMC = ADC_SAMC;
    AD1CON3bits.ADCS = ADC_ADCS;
    AD1CSSL = SCAN_INPUTS;
    IFS0bits.AD1IF = 0; // polled, no interrupt
    AD1CON1bits.ADON = 1;

    joystick_calibrate();
    joystick_update();
}

void joystick_calibrate(void) {
    uint32_t sum_x = 0, sum_y = 0;
    uint8_t i;

    wait_scan(); // skip the scan in progress
    for (i = 0; i < CAL_SAMPLES; i++) {
        wait_scan();
        sum_x += X_BUF;
        sum_y += Y_BUF;
    }
    g_center_x = (uint16_t)(sum_x / CAL_SAMPLES);
    g_center_y = (uint16_t)(sum_y / CAL_SAMPLES);
}

void joystick_update(void) {
    g_raw_x = X_BUF;
    g_raw_y = Y_BUF;
}

int16_t joystick_x(void) {
    return apply_deadzone((int16_t)(g_raw_x - g_center_x));
}

int16_t joystick_y(void) {
    return apply_deadzone((int16_t)(g_raw_y - g_center_y));
}

uint16_t joystick_raw_x(void) { return g_raw_x; }

uint16_t joystick_raw_y(void) { return g_raw_y; }
