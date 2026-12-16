/*
 * File:   clock.h
 * Author: ijh
 *
 * Created on December 16, 2026
 *
 * System clock. FNOSC = FRCPLL in main.c selects the 8 MHz FRC with the 4x
 * PLL. init_clock() sets the FRC postscaler to 1:1 for 32 MHz Fosc, 16 MIPS.
 *
 * Pins: none.
 */

#ifndef CLOCK_H
#define CLOCK_H

#define FOSC 32000000UL // 8 MHz FRC x 4 PLL
#define FCY (FOSC / 2)  // instruction clock, 16 MIPS

/**
 * @brief Set the FRC postscaler to 1:1 so FCY is 16 MHz.
 *
 * The postscaler usually resets to 2:1.
 */
void init_clock(void);

#endif /* CLOCK_H */
