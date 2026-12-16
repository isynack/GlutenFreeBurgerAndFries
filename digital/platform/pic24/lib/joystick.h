/*
 * File:   joystick.h
 * Author: ijh
 *
 * Created on December 16, 2026
 *
 * Analog thumbstick. ADC1 scans both axes continuously and
 * joystick_update() copies the latest results once a frame.
 *
 * Pins (28-pin DIP):
 *   RA0 / AN0  (pin 2)  X axis, analog input
 *   RA1 / AN1  (pin 3)  Y axis, analog input
 *
 * Peripherals: ADC1 (polled).
 */

#ifndef JOYSTICK_H
#define JOYSTICK_H

#include <stdint.h>

#define JOYSTICK_FULL_SCALE 1023 // 10-bit ADC

/* Offsets from center smaller than this read as 0 */
#ifndef JOYSTICK_DEADZONE
#define JOYSTICK_DEADZONE 51 // ~10% of full scale
#endif

/**
 * @brief Start ADC1 scanning AN0 and AN1 and calibrate the center.
 */
void init_joystick(void);

/**
 * @brief Set the center to the current stick position.
 */
void joystick_calibrate(void);

/**
 * @brief Copy the latest X and Y results.
 */
void joystick_update(void);

/**
 * @brief X offset from center at the last joystick_update().
 *
 * @return ~-512 to +511 with 0 inside the deadzone.
 */
int16_t joystick_x(void);

/**
 * @brief Y offset from center at the last joystick_update().
 *
 * @return ~-512 to +511 with 0 inside the deadzone.
 */
int16_t joystick_y(void);

/**
 * @brief Raw X result at the last joystick_update().
 *
 * @return 0 to JOYSTICK_FULL_SCALE.
 */
uint16_t joystick_raw_x(void);

/**
 * @brief Raw Y result at the last joystick_update().
 *
 * @return 0 to JOYSTICK_FULL_SCALE.
 */
uint16_t joystick_raw_y(void);

#endif /* JOYSTICK_H */
