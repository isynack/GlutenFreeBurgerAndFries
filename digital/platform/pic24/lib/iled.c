/*
 * File:   iled.c
 * Author: ijh
 *
 * Created on December 15, 2026, 8:45 PM
 */

#include "iled.h"
#include "clock.h" // FCY for libpic30.h
#include "xc.h"
#include <libpic30.h>

/* Pin configurations (iled.s writes LATA4 directly) */
#define ILED_LAT LATAbits.LATA4
#define ILED_TRIS TRISAbits.TRISA4

#define LATCH_US 300    // reset/latch low time, WS2812B min 280 us
#define DISI_MAX 0x3FFF // max DISI count, cleared early with DISICNT = 0
#define WHEEL_THIRD 85  // 256 / 3, one color transition per third

/* Bit routines in iled.s */
void iled_write_0(void);
void iled_write_1(void);

/* Send one byte, MSB first */
static void write_byte(uint8_t byte) {
    uint8_t i;
    for (i = 0; i < 8; i++) {
        if (byte & 0x80)
            iled_write_1();
        else
            iled_write_0();
        byte <<= 1;
    }
}

void init_iled(void) {
    ILED_LAT = 0; // idle low
    ILED_TRIS = 0;
    __delay_us(LATCH_US);
    iled_set(0, 0, 0);
}

void iled_set(uint8_t r, uint8_t g, uint8_t b) {
    __builtin_disi(DISI_MAX); // interrupts would break the bit timing
    write_byte(r);
    write_byte(g);
    write_byte(b);
    DISICNT = 0;
    __delay_us(LATCH_US);
}

iled_color_t iled_wheel(uint8_t pos) {
    pos = 255 - pos;
    if (pos < WHEEL_THIRD) { // blue to red
        return (iled_color_t){255 - pos * 3, 0, pos * 3};
    }
    if (pos < 2 * WHEEL_THIRD) { // green to blue
        pos -= WHEEL_THIRD;
        return (iled_color_t){0, pos * 3, 255 - pos * 3};
    }
    pos -= 2 * WHEEL_THIRD; // red to green
    return (iled_color_t){pos * 3, 255 - pos * 3, 0};
}
