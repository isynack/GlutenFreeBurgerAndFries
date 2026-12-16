#ifndef INPUT_PINS_H
#define INPUT_PINS_H

#include <xc.h>

// Joystick X: RA0 / AN0
#define JOYSTICK_X_CHANNEL 0u
#define JOYSTICK_X_TRIS TRISAbits.TRISA0

// Joystick Y: RA1 / AN1
#define JOYSTICK_Y_CHANNEL 1u
#define JOYSTICK_Y_TRIS TRISAbits.TRISA1

// Joystick switch: RB12 / RP12 / IC1
#define JOYSTICK_SW_TRIS TRISBbits.TRISB12
#define JOYSTICK_SW_PORT PORTBbits.RB12
#define JOYSTICK_SW_PULLUP CNPU1bits.CN14PUE
#define JOYSTICK_SW_RP 12u

// External button 1: RB13 / RP13 / IC2
#define BUTTON1_TRIS TRISBbits.TRISB13
#define BUTTON1_PORT PORTBbits.RB13
#define BUTTON1_PULLUP CNPU1bits.CN13PUE
#define BUTTON1_RP 13u

// External button 2: RB14 / RP14 / IC3
#define BUTTON2_TRIS TRISBbits.TRISB14
#define BUTTON2_PORT PORTBbits.RB14
#define BUTTON2_PULLUP CNPU1bits.CN12PUE
#define BUTTON2_RP 14u

// Analog and digital pin configuration
#define INPUT_ANALOG_MASK 0x0003u
#define INPUT_DIGITAL_MASK 0x1C00u

// Timer2 debounce configuration
#define INPUT_FCY 16000000UL
#define INPUT_TIMER_PRESCALE 256UL
#define DEBOUNCE_MS 20UL

#define DEBOUNCE_TICKS \
((INPUT_FCY / INPUT_TIMER_PRESCALE) * DEBOUNCE_MS / 1000UL)

#endif