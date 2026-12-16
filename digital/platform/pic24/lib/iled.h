/*
 * File:   iled.h
 * Author: ijh
 *
 * Created on December 15, 2026, 8:45 PM
 *
 * Single WS2812-style RGB LED, bit-banged by the timed routines in iled.s.
 * Bytes are sent in red, green, blue order.
 *
 * Pins (28-pin DIP):
 *   RA4  (pin 12)  iLED data, output
 *
 * Peripherals: none. Interrupts are disabled (DISI) for ~45 us per color.
 */

#ifndef ILED_H
#define ILED_H

#include <stdint.h>

typedef struct {
    uint8_t red;
    uint8_t green;
    uint8_t blue;
} iled_color_t;

/**
 * @brief Set the data pin low and turn the LED off.
 *
 * Call after init_clock(). The iled.s timing assumes 16 MIPS.
 */
void init_iled(void);

/**
 * @brief Set the LED color.
 *
 * Blocks for ~350 us (data and latch time).
 *
 * @param r Red, 0-255.
 * @param g Green, 0-255.
 * @param b Blue, 0-255.
 */
void iled_set(uint8_t r, uint8_t g, uint8_t b);

/**
 * @brief Get a color from the color wheel.
 *
 * pos 0 to 255 runs red, green, blue, back to red.
 *
 * @param pos Wheel position.
 * @return Fully saturated color.
 */
iled_color_t iled_wheel(uint8_t pos);

#endif /* ILED_H */
