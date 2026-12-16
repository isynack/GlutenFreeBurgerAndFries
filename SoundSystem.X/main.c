#define FCY 16000000UL

#include "xc.h"
#include "delay.h"
#include "../digital/platform/pic24/game_effects.h"
#include <libpic30.h>

// CW1: FLASH CONFIGURATION WORD 1
#pragma config ICS = PGx1
#pragma config FWDTEN = OFF
#pragma config GWRP = OFF
#pragma config GCP = OFF
#pragma config JTAGEN = OFF

// CW2: FLASH CONFIGURATION WORD 2
#pragma config I2C1SEL = PRI
#pragma config IOL1WAY = OFF
#pragma config OSCIOFNC = ON
#pragma config FCKSM = CSECME
#pragma config FNOSC = FRCPLL


// Buttons (active low, wired from the pin to GND, internal pull-ups enabled)
#define BTN_COIN    PORTBbits.RB12      // pin 23
#define BTN_DAMAGE  PORTBbits.RB13      // pin 24
#define BTN_LEVEL   PORTBbits.RB14      // pin 25

// A pointer to a "send one byte" function, so one df_cmd works for both UARTs
typedef void (*uart_tx_fn)(unsigned char);


void delay(int delay_in_ms) {
    for (int i = 0; i < delay_in_ms; i++) {
        delay1ms();
    }
}

// Sends 1 byte over UART1 (music DFPlayer) out of RP10, pin 21
void uart1_send(unsigned char data) {
    while (U1STAbits.UTXBF);    // Wait until the transmit buffer has room
    U1TXREG = data;
}

// Sends 1 byte over UART2 (sound effects DFPlayer) out of RP6, pin 15
void uart2_send(unsigned char data) {
    while (U2STAbits.UTXBF);    // Wait until the transmit buffer has room
    U2TXREG = data;
}

// Sends a 10-byte command packet to a DFPlayer Mini using the given UART send function
void df_cmd(uart_tx_fn tx, unsigned char cmd, unsigned char param1, unsigned char param2) {
    unsigned int checksum = 0 - (0xFF + 0x06 + cmd + 0x00 + param1 + param2);

    tx(0x7E);                               // Start byte
    tx(0xFF);                               // Version
    tx(0x06);                               // Length
    tx(cmd);                                // Command
    tx(0x00);                               // Feedback (0 = no reply)
    tx(param1);                             // Data high byte
    tx(param2);                             // Data low byte
    tx((unsigned char)(checksum >> 8));     // Checksum high byte
    tx((unsigned char)(checksum & 0xFF));   // Checksum low byte
    tx(0xEF);                               // End byte
}

// Initializes the clock, pins, buttons, and both UARTs
void setup(void) {
    CLKDIVbits.RCDIV = 0;
    AD1PCFG = 0xFFFF;           // set all pins to digital

    // UART1: music DFPlayer
    TRISBbits.TRISB10 = 0;      // RP10 output -> 1k resistor -> music DFPlayer RX
    TRISBbits.TRISB11 = 1;      // RP11 input  <- music DFPlayer TX

    // UART2: sound effects DFPlayer (transmit only)
    TRISBbits.TRISB6 = 0;       // RP6 output -> 1k resistor -> SFX DFPlayer RX

    // Buttons: inputs with internal pull-ups
    TRISBbits.TRISB12 = 1;
    TRISBbits.TRISB13 = 1;
    TRISBbits.TRISB14 = 1;
    CNPU1bits.CN14PUE = 1;      // RB12 pull-up
    CNPU1bits.CN13PUE = 1;      // RB13 pull-up
    CNPU1bits.CN12PUE = 1;      // RB14 pull-up

    __builtin_write_OSCCONL(OSCCON & 0xBF);
    RPOR5bits.RP10R = 3;        // RP10 is U1TX
    RPINR18bits.U1RXR = 11;     // RP11 is U1RX
    RPOR3bits.RP6R = 5;         // RP6 is U2TX
    __builtin_write_OSCCONL(OSCCON | 0x40);

    U1MODE = 0;                 // clear mode register
    U1BRG = 103;                // 9600 baud at Fcy = 16 MHz
    U1STA = 0;
    U1MODEbits.UARTEN = 1;      // Enable UART1 module
    U1STAbits.UTXEN = 1;        // Enable UART1 transmitter

    U2MODE = 0;
    U2BRG = 103;                // 9600 baud at Fcy = 16 MHz
    U2STA = 0;
    U2MODEbits.UARTEN = 1;      // Enable UART2 module
    U2STAbits.UTXEN = 1;        // Enable UART2 transmitter

    delay(1500);                // Wait for both DFPlayer Minis to boot
}

static volatile unsigned int pending_level_ticks;

/* Bench only. The integrated game supplies its own 16 ms ticks. */
void __attribute__((interrupt, no_auto_psv)) _T1Interrupt(void) {
    _T1IF = 0;
    if (pending_level_ticks < UINT16_MAX)
        ++pending_level_ticks;
}

int main(void) {
    static GameState game; /* Watch game.coins, game.phase and game.progress in MPLAB. */
    unsigned previous = 0, stable = 0;
    setup();

    // Music DFPlayer
    df_cmd(uart1_send, 0x06, 0x00, 30);     // volume 30
    delay(100);
    df_cmd(uart1_send, 0x07, 0x00, 1);      // EQ
    delay(100);
    df_cmd(uart1_send, 0x12, 0x00, 1);      // play MP3/0001.mp3

    // Sound effects DFPlayer
    df_cmd(uart2_send, 0x06, 0x00, 25);     // volume 25
    delay(100);

    game_reset(&game);
    T1CON = 0;
    T1CONbits.TCKPS = 2;  // 16 MHz / 64 = 250 kHz
    PR1 = 250u * LEVEL_TICK_MS - 1u;
    TMR1 = 0;
    _T1IF = 0;
    _T1IE = 1;
    T1CONbits.TON = 1;

    while (1) {
        effects_service();
        if (!pending_level_ticks) continue;
        _T1IE = 0;
        --pending_level_ticks;
        _T1IE = 1;

        /* Two matching samples debounce both edges without blocking UART2. */
        unsigned raw = (!BTN_COIN ? 1u : 0u) | (!BTN_DAMAGE ? 2u : 0u)
                     | (!BTN_LEVEL ? 4u : 0u);
        unsigned pressed = 0;
        if (raw == previous) {
            pressed = raw & ~stable;
            stable = raw;
        }
        previous = raw;
        if (game.phase != GAME_RUNNING) {
            if (pressed & 4u) {
                effects_reset();
                game_reset(&game);
            }
            continue;
        }
        /* RB14 fast-forwards to the next level during a live run. */
        if (pressed & 4u) game.progress.ticks = LEVEL_TICKS - 1u;
        GameCue cue = game_step(&game, (uint8_t)(pressed & 1u),
                                (pressed & 2u) != 0, false);
        effects_request(cue);
    }
}
