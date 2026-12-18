/*
 * File:   button.h
 * Author: ijh
 *
 * Created on December 16, 2026
 *
 * Push buttons, B1 and B2, active low with internal pull-ups.
 * Polled by calling button_update() once a frame before reading button state.
 *
 * Pins (28-pin DIP):
 *   RA2 / CN30  (pin 9)   B1, input with pull-up
 *   RB4 / CN1   (pin 11)  B2, input with pull-up
 *
 * Peripherals: none.
 */

#ifndef BUTTON_H
#define BUTTON_H

#include <stdbool.h>

/* Matching button_update() reads needed to accept a new state */
#ifndef BUTTON_DEBOUNCE_READS
#define BUTTON_DEBOUNCE_READS 2
#endif

typedef enum { BUTTON_B1, BUTTON_B2, BUTTON_COUNT } button_t;

/**
 * @brief Set the button pins as inputs with pull-ups.
 */
void init_button(void);

/* Timer1 samples the pins every 5 ms. Two matching reads debounce an edge. */
void button_sample(void);

/**
 * @brief Read and debounce all buttons.
 *
 * Call once per frame.
 */
void button_update(void);

/**
 * @brief Check if a button is held.
 *
 * @param b Button to check.
 * @return true if held at the last button_update().
 */
bool button_held(button_t b);

/**
 * @brief Check if a button was pressed at the last button_update().
 *
 * @param b Button to check.
 * @return true once per press.
 */
bool button_pressed(button_t b);

/**
 * @brief Check if a button was released at the last button_update().
 *
 * @param b Button to check.
 * @return true once per release.
 */
bool button_released(button_t b);

#endif /* BUTTON_H */
