/*
 * File:   button.c
 * Author: ijh
 *
 * Created on December 16, 2026
 */

#include "button.h"
#include "xc.h"
#include <stdint.h>

/* Pin configurations */
#define B1_PORT PORTAbits.RA2
#define B1_TRIS TRISAbits.TRISA2
#define B1_PULLUP CNPU2bits.CN30PUE
#define B2_PORT PORTBbits.RB4
#define B2_TRIS TRISBbits.TRISB4
#define B2_PULLUP CNPU1bits.CN1PUE

static volatile uint8_t pending, stable;
static uint8_t g_held;                // debounced state, bit n = button n
static uint8_t g_changed;             // bits changed by the last update
static uint8_t g_count[BUTTON_COUNT]; // consecutive reads that differ

/* Raw button state, bit n = button n down */
static uint8_t read_raw(void) {
    uint8_t raw = 0;
    if (!B1_PORT) // active low
        raw |= 1u << BUTTON_B1;
    if (!B2_PORT)
        raw |= 1u << BUTTON_B2;
    return raw;
}

void init_button(void) {
    B1_TRIS = 1; // input
    B1_PULLUP = 1;
    B2_TRIS = 1;
    B2_PULLUP = 1;
}

void button_sample(void) {
    uint8_t raw = read_raw();
    uint8_t held = stable;
    uint8_t i;

    for (i = 0; i < BUTTON_COUNT; i++) {
        uint8_t mask = (uint8_t)(1u << i);
        if ((raw ^ held) & mask) {
            if (++g_count[i] >= BUTTON_DEBOUNCE_READS) {
                held ^= mask; // accept the new state
                g_count[i] = 0;
            }
        } else {
            g_count[i] = 0; // bounce, reset the count
        }
    }

    pending |= (uint8_t)(held & ~stable);
    stable = held;
}

void button_update(void) {
    /* Preserve short presses that began and ended during the LCD transfer. */
    uint16_t enabled = _T1IE;
    _T1IE = 0;
    uint8_t held = stable | pending;
    pending = 0;
    _T1IE = enabled;
    g_changed = held ^ g_held;
    g_held = held;
}

bool button_held(button_t b) { return (g_held >> b) & 1u; }

bool button_pressed(button_t b) { return ((g_changed & g_held) >> b) & 1u; }

bool button_released(button_t b) { return ((g_changed & ~g_held) >> b) & 1u; }
