/*
 * File:   clock.c
 * Author: ijh
 *
 * Created on December 16, 2026
 */

#include "clock.h"
#include "xc.h"

#define FRC_POSTSCALE_1 0 // RCDIV for FRC / 1

void init_clock(void) {
    CLKDIVbits.RCDIV = FRC_POSTSCALE_1; // 32 MHz Fosc, 16 MHz Fcy
}
