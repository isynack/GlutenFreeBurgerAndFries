#ifndef INPUT_H
#define INPUT_H

#include "platform.h"

// Initialize ADC1, Timer2, IC1, IC2, IC3, and input pins
void input_init(void);

// Return the latest debounced button bitmask.
uint16_t input_read_buttons(void);

// Retrieve the latest joystick and button states.
void platform_get_input(PlatformInput *input);

#endif