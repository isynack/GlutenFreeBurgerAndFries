#include <xc.h>
#include <stdint.h>
#include "input.h"
#include "game_input.h"

#pragma config ICS = PGx1
#pragma config FWDTEN = OFF
#pragma config GWRP = OFF
#pragma config GCP = OFF
#pragma config JTAGEN = OFF
#pragma config I2C1SEL = PRI
#pragma config IOL1WAY = OFF
#pragma config OSCIOFNC = ON
#pragma config FCKSM = CSECME
#pragma config FNOSC = FRCPLL

PlatformInput raw_input;
GameInput game_input;

volatile uint16_t joystick_x;
volatile uint16_t joystick_y;

volatile int16_t move_x;
volatile int16_t move_y;

volatile uint16_t joystick_sw;
volatile uint16_t button1;
volatile uint16_t button2;

volatile uint16_t buttons;
volatile uint16_t pressed;
volatile uint16_t released;

int main(void) {

    CLKDIVbits.RCDIV = 0;

    input_init();
    game_input_init();
    while (1) {

        platform_get_input(&raw_input);
        game_input_update(&raw_input, &game_input);

        // Raw joystick readings
        joystick_x = raw_input.stick_x;
        joystick_y = raw_input.stick_y;

        // Processed joystick readings
        move_x = game_input.move_x;
        move_y = game_input.move_y;

        // Individual button states
        joystick_sw = (raw_input.buttons & BTN_USE) != 0;
        button1 = (raw_input.buttons & BTN_FIRE) != 0;
        button2 = (raw_input.buttons & BTN_STRAFE) != 0;

        // Combined button states
        buttons = game_input.held;
        pressed = game_input.pressed;
        released = game_input.released;

    }

    return 0;
}

// TODO: Write and test display driver for Adafruit ST series display based on driver