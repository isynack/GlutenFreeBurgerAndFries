/*
 * File:   time.c
 * Author: ijh
 *
 * Created on December 15, 2026, 8:00 PM
 */

#include "tick.h"
#include "button.h"
#include "clock.h"
#include "xc.h"

/* Timer1 configuration */
#define TICK_HZ 1000UL
#define T1_PRESCALE 8UL   // Timer1 at FCY / 8 = 2 MHz
#define T1_TCKPS_1_8 0b01 // TCKPS for 1:8
#define DISI_MAX 0x3FFF   // max DISI count, cleared early with DISICNT = 0

static volatile uint32_t g_millis;

/* Tick interrupt */

void __attribute__((interrupt, no_auto_psv)) _T1Interrupt(void) {
    static uint8_t sample_ms;
    g_millis++;
    if (++sample_ms == 5) {
        sample_ms = 0;
        button_sample();
    }
    IFS0bits.T1IF = 0;
}

/* Public API */

void init_time(void) {
    T1CON = 0; // timer off during configuration
    T1CONbits.TCKPS = T1_TCKPS_1_8;
    TMR1 = 0;
    PR1 = (uint16_t)(FCY / T1_PRESCALE / TICK_HZ - 1); // 2 MHz / 2000 = 1 kHz

    IPC0bits.T1IP = TIME_IRQ_PRIORITY;
    IFS0bits.T1IF = 0;
    IEC0bits.T1IE = 1;
    T1CONbits.TON = 1;
}

uint32_t time_millis(void) {
    uint32_t t;
    // bc 32-bit read takes two instructions we must block tick
    __builtin_disi(DISI_MAX);
    t = g_millis;
    DISICNT = 0;
    return t;
}

void delay_ms(uint16_t ms) {
    uint32_t start = time_millis();
    while ((time_millis() - start) < ms)
        ;
}
