/*
 * File:   time.h
 * Author: ijh
 *
 * Created on December 15, 2026, 8:00 PM
 *
 * Millisecond counter with 1 kHz Timer1 interrupt.
 *
 * Pins: none.
 *
 * Peripherals: Timer1, interrupt priority TIME_IRQ_PRIORITY.
 */

#ifndef TIME_H
#define TIME_H

#include <stdint.h>

#ifndef TIME_IRQ_PRIORITY
#define TIME_IRQ_PRIORITY 4 // below audio
#endif

/**
 * @brief Start the 1 kHz Timer1 interrupt.
 *
 * Call after init_clock() and before init_lcd(), which uses delay_ms().
 */
void init_time(void);

/**
 * @brief Milliseconds since init_time().
 *
 * Wraps after ~49 days. Compare times with (int32_t)(a - b) to handle the
 * wrap.
 *
 * @return Millisecond count.
 */
uint32_t time_millis(void);

/**
 * @brief Busy-wait for a number of milliseconds.
 *
 * Needs the Timer1 interrupt, so do not call from an interrupt at
 * TIME_IRQ_PRIORITY or higher.
 *
 * @param ms Milliseconds to wait (actual wait is ms - 1 to ms).
 */
void delay_ms(uint16_t ms);

#endif /* TIME_H */
