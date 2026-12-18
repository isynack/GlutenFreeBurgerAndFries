/*
 * File:   main.c
 * Author: ijh
 *
 * Created on November 22, 2026, 7:49 PM
 */

#include "lib/button.h"
#include "lib/clock.h"
#include "lib/iled.h"
#include "lib/joystick.h"
#include "lib/lcd.h"
#include "lib/tick.h"
#include "lib/dfplayer.h"
#include "platform.h"
#include "xc.h"

/* Configuration bits */
#pragma config ICS = PGx1   // debug on PGEC1/PGED1 (pins 5/4)
#pragma config FWDTEN = OFF // watchdog off during development
#pragma config GWRP = OFF   // General Code Segment Write Protect is off, writes
                            // to program memory are allowed
#pragma config GCP = OFF    // General Code Segment Code Protect is off, code
                            // protection is disabled
#pragma config JTAGEN = OFF // JTAG would claim pins 17, 18, 21, 22
#pragma config I2C1SEL = PRI  // I2C1 Pin Select (Default SCL1/SDA1 pins)
#pragma config IOL1WAY = OFF  // allow PPS changes more than once
#pragma config OSCIOFNC = ON  // OSCO pin (pin 10) becomes RA3 GPIO
#pragma config FCKSM = CSECME // Clock Switching and Monitor (Clock Switching
                              // Enabled, Fail-Safe Clock Monitored Enabled)
#pragma config POSCMOD = NONE // no crystal to free pins 9 and 10
#pragma config FNOSC = FRCPLL // 8 MHz FRC x 4 PLL = 32 MHz, 16 MIPS

/*
 * Pin map (28-pin DIP) [owner module]:
 *    2  RA0 / AN0    joystick X                  [joystick]
 *    3  RA1 / AN1    joystick Y                  [joystick]
 *    4  RB0          PGED1 debug                 [config bits]
 *    5  RB1          PGEC1 debug                 [config bits]
 *    6  RB2 / RP2    U2TX -> effects RX          [DFPlayer]
 *    7  RB3 / RP3    U2RX <- effects TX          [DFPlayer]
 *    9  RA2          pause / resume              [button]
 *   10  RA3          free
 *   11  RB4          restart after death         [button]
 *   12  RA4          iLED data                   [iled]
 *   14  RB5          LCD D/C                     [lcd]
 *   15  RB6          LCD CS                      [lcd]
 *   16  RB7          LCD RESET                   [lcd]
 *   17  RB8 / RP8    SCK1OUT                     [lcd]
 *   18  RB9 / RP9    SDO1                        [lcd]
 *   23  RB12 / RP12  unused (UART1 reserved for music)
 *   24  RB13 / RP13  unused (flash CS disabled)
 *   25  RB14 / RP14  U1TX -> music RX            [DFPlayer]
 *   26  RB15 / RP15  U1RX <- music TX            [DFPlayer]
 */

int main(void) {
    init_clock();
    init_button();
    init_time();
    init_lcd();
    init_joystick();
    dfplayer_init();
    init_iled();

    init_platform();
    button_update(); // discard taps during the DFPlayer boot delay
    init_core();

    uint16_t previous = platform_get_ticks();
    do {
        uint16_t now = platform_get_ticks();
        dfplayer_service((uint16_t)(now - previous));
        previous = now;
        button_update(); // read inputs once per frame
        joystick_update();
    } while (core_frame());
    return 0;
}
