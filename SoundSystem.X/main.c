#define FCY 16000000UL


#include "xc.h"
#include "delay.h"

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


#include "../digital/platform/pic24/game_effects.h"

typedef struct {
    unsigned char data[10], used;
} Receiver;

static Receiver music_rx, effects_rx;
volatile uint16_t music_track = 1, music_count, music_finished, effects_finished;
volatile uint16_t music_error, effects_error, test_effect;
static unsigned int finish_guard;

static void send_byte(unsigned char uart, unsigned char value) {
    if (uart == 1) {
        while (U1STAbits.UTXBF) {}
        U1TXREG = value;
    } else {
        while (U2STAbits.UTXBF) {}
        U2TXREG = value;
    }
}

static void command(unsigned char uart, unsigned char cmd, uint16_t value) {
    unsigned char hi = value >> 8, lo = value & 255;
    uint16_t sum = 0u - (0xffu + 6u + cmd + hi + lo);
    unsigned char packet[] = {0x7e, 0xff, 6, cmd, 0, hi, lo, sum >> 8, sum & 255, 0xef};
    for (unsigned i = 0; i < sizeof packet; ++i) send_byte(uart, packet[i]);
}

static void handle_reply(Receiver *rx, unsigned char cmd, uint16_t value) {
    if (rx == &effects_rx) {
        if (cmd == 0x3d) ++effects_finished;
        if (cmd == 0x40) effects_error = value;
        return;
    }
    if (cmd == 0x40) music_error = value;
    // The music card should contain only consecutive /MP3/NNNN.mp3 files.
    if (cmd == 0x48 && value && value <= 3000) music_count = value;
    if (cmd != 0x3d || finish_guard) return;
    ++music_finished;
    finish_guard = 500; // Some players report the same finish twice.
    if (music_count) {
        music_track = music_track >= music_count ? 1 : music_track + 1;
        command(1, 0x12, music_track);
    } else {
        music_track = 0; // Unknown index. Let the module select the next file.
        command(1, 0x01, 0);
    }
}

static void receive_byte(Receiver *rx, unsigned char b) {
    unsigned char *p = rx->data;
    if (!rx->used && b != 0x7e) return;
    p[rx->used++] = b;
    if (rx->used < sizeof rx->data) return;
    uint16_t sum = ((uint16_t)p[7] << 8) | p[8];
    for (unsigned i = 1; i <= 6; ++i) sum += p[i];
    if (p[1] == 0xff && p[2] == 6 && !sum && b == 0xef) {
        rx->used = 0;
        handle_reply(rx, p[3], ((uint16_t)p[5] << 8) | p[6]);
        return;
    }
    // Preserve a partial packet after noise or a dropped byte.
    unsigned start = 1;
    while (start < 10 && p[start] != 0x7e) ++start;
    rx->used = 0;
    while (start < 10) p[rx->used++] = p[start++];
}

static void poll_players(void) {
    if (U1STAbits.OERR) { U1STAbits.OERR = 0; music_rx.used = 0; }
    if (U2STAbits.OERR) { U2STAbits.OERR = 0; effects_rx.used = 0; }
    while (U1STAbits.URXDA) receive_byte(&music_rx, U1RXREG);
    while (U2STAbits.URXDA) receive_byte(&effects_rx, U2RXREG);
}

int main(void) {
    CLKDIVbits.RCDIV = 0;
    AD1PCFGbits.PCFG10 = AD1PCFGbits.PCFG9 = 1;
    AD1PCFGbits.PCFG4 = AD1PCFGbits.PCFG5 = 1;
    LATBbits.LATB14 = LATBbits.LATB2 = 1;
    TRISBbits.TRISB14 = TRISBbits.TRISB2 = 0;
    TRISBbits.TRISB15 = TRISBbits.TRISB3 = 1;
    __builtin_write_OSCCONL(OSCCON & 0xbf);
    RPOR7bits.RP14R = 3;       // 25 -> music RX
    RPINR18bits.U1RXR = 15;    // 26 <- music TX
    RPOR1bits.RP2R = 5;        // 6 -> effects RX
    RPINR19bits.U2RXR = 3;     // 7 <- effects TX
    __builtin_write_OSCCONL(OSCCON | 0x40);

    U1MODE = U2MODE = 0;
    U1STA = U2STA = 0;
    U1BRG = U2BRG = 103;
    U1MODEbits.UARTEN = U2MODEbits.UARTEN = 1;
    U1STAbits.UTXEN = U2STAbits.UTXEN = 1;

    __delay_ms(3000);
    command(1, 0x06, 30); 
    command(2, 0x06, 18);
    __delay_ms(100);
    command(1, 0x07, 1);
    __delay_ms(100);
    command(1, 0x12, 1);
    unsigned query_delay = 500;
    for (;;) {
        poll_players();
        if (query_delay && !--query_delay) command(1, 0x48, 0);
        if (test_effect) {
            if (test_effect <= CUE_LEVEL) effects_request((GameCue)test_effect);
            test_effect = 0;
        }
        effects_service();
        __delay_ms(1);
        if (finish_guard) --finish_guard;
    }
}

// Previous bench code is commented out for the pin 25 test.
// #define MUSIC_ONLY 1
// #include "../digital/platform/pic24/game_effects.h"
// // Buttons (active low, wired from the pin to GND, internal pull-ups enabled)
// #define BTN_COIN    PORTBbits.RB12      // pin 23
// #define BTN_DAMAGE  PORTBbits.RB13      // pin 24
// #define BTN_LEVEL   PORTBbits.RB2      // pin 6
//
// // A pointer to a "send one byte" function, so one df_cmd works for both UARTs
// typedef void (*uart_tx_fn)(unsigned char);
//
//
// void delay(int delay_in_ms) {
//     for (int i = 0; i < delay_in_ms; i++) {
//         delay1ms();
//     }
// }
//
// // Sends 1 byte over UART1 (music DFPlayer) out of RP14, pin 25
// void uart1_send(unsigned char data) {
//     while (U1STAbits.UTXBF);    // Wait until the transmit buffer has room
//     U1TXREG = data;
// }
//
// // Sends 1 byte over UART2 (sound effects DFPlayer) out of RP6, pin 15
// void uart2_send(unsigned char data) {
//     while (U2STAbits.UTXBF);    // Wait until the transmit buffer has room
//     U2TXREG = data;
// }
//
// // Sends a 10-byte command packet to a DFPlayer Mini using the given UART send function
// void df_cmd(uart_tx_fn tx, unsigned char cmd, unsigned char param1, unsigned char param2) {
//     unsigned char feedback = 0; // Match the original player commands.
//     unsigned int checksum = 0 - (0xFF + 0x06 + cmd + feedback + param1 + param2);
//
//     tx(0x7E);                               // Start byte
//     tx(0xFF);                               // Version
//     tx(0x06);                               // Length
//     tx(cmd);                                // Command
//     tx(feedback);                           // No ACK requested
//     tx(param1);                             // Data high byte
//     tx(param2);                             // Data low byte
//     tx((unsigned char)(checksum >> 8));     // Checksum high byte
//     tx((unsigned char)(checksum & 0xFF));   // Checksum low byte
//     tx(0xEF);                               // End byte
// }
//
// // MPLAB Watches: count only complete, checksum-valid music replies.
// volatile unsigned int music_replies, music_acks, music_last_command;
// volatile unsigned int music_error, music_status = 0xffff;
//
// void __attribute__((interrupt, no_auto_psv)) _U1RXInterrupt(void) {
//     static unsigned char frame[10], used;
//     _U1RXIF = 0;
//     if (U1STAbits.OERR) {
//         U1STAbits.OERR = 0;
//         used = 0;
//     }
//     while (U1STAbits.URXDA) {
//         unsigned bad = U1STAbits.FERR || U1STAbits.PERR;
//         unsigned char b = U1RXREG;
//         if (bad) { used = 0; continue; }
//         if (!used && b != 0x7e) continue;
//         frame[used++] = b;
//         if (used < sizeof frame) continue;
//         unsigned int sum = ((unsigned int)frame[7] << 8) | frame[8];
//         for (unsigned i = 1; i <= 6; ++i) sum += frame[i];
//         if (frame[1] == 0xff && frame[2] == 6 && b == 0xef && sum == 0) {
//             music_last_command = frame[3];
//             ++music_replies;
//             if (frame[3] == 0x41) ++music_acks;
//             if (frame[3] == 0x40) music_error = frame[6];
//             if (frame[3] == 0x42) music_status = frame[6];
//             used = 0;
//         } else {
//             unsigned start = 1;
//             while (start < sizeof frame && frame[start] != 0x7e) ++start;
//             used = 0;
//             while (start < sizeof frame) frame[used++] = frame[start++];
//         }
//     }
// }
//
// // Initializes the clock, pins, buttons, and both UARTs
// void setup(void) {
//     CLKDIVbits.RCDIV = 0;
//     AD1PCFG = 0xFFFF;           // set all pins to digital
//
//     // UART1: music DFPlayer
//     LATBbits.LATB14 = 1;         // UART idle high
//     TRISBbits.TRISB14 = 0;       // RP14 output -> 1k resistor -> music DFPlayer RX
//     TRISBbits.TRISB15 = 1;       // pin 26 receives music DFPlayer TX
//
// #if !MUSIC_ONLY
//     // UART2: sound effects DFPlayer (transmit only)
//     TRISBbits.TRISB6 = 0;       // RP6 output -> 1k resistor -> SFX DFPlayer RX
//
//     // Buttons: inputs with internal pull-ups
//     TRISBbits.TRISB12 = 1;
//     TRISBbits.TRISB13 = 1;
//     TRISBbits.TRISB2 = 1;
//     CNPU1bits.CN14PUE = 1;      // RB12 pull-up
//     CNPU1bits.CN13PUE = 1;      // RB13 pull-up
//     CNPU1bits.CN6PUE = 1;      // RB2 pull-up
//
// #endif
//     __builtin_write_OSCCONL(OSCCON & 0xBF);
//     RPOR7bits.RP14R = 3;         // RP14 is U1TX
//     RPINR18bits.U1RXR = 15;     // RP15 is U1RX
// #if !MUSIC_ONLY
//     RPOR3bits.RP6R = 5;         // RP6 is U2TX
// #endif
//     __builtin_write_OSCCONL(OSCCON | 0x40);
//
//     U1MODE = 0;                 // clear mode register
//     U1BRG = 103;                // 9600 baud at Fcy = 16 MHz
//     U1STA = 0;
//     _U1RXIF = 0;
//     _U1RXIE = 1;
//     U1MODEbits.UARTEN = 1;      // Enable UART1 module
//     U1STAbits.UTXEN = 1;        // Enable UART1 transmitter
//
// #if !MUSIC_ONLY
//     U2MODE = 0;
//     U2BRG = 103;                // 9600 baud at Fcy = 16 MHz
//     U2STA = 0;
//     U2MODEbits.UARTEN = 1;      // Enable UART2 module
//     U2STAbits.UTXEN = 1;        // Enable UART2 transmitter
//
// #endif
//     delay(1500);                // Allow time for SD card initialization
// }
//
// static volatile unsigned int pending_level_ticks;
//
// /* Bench only. The integrated game supplies its own 16 ms ticks. */
// void __attribute__((interrupt, no_auto_psv)) _T1Interrupt(void) {
//     _T1IF = 0;
//     if (pending_level_ticks < UINT16_MAX)
//         ++pending_level_ticks;
// }
//
// int main(void) {
// #if !MUSIC_ONLY
//     static GameState game; /* Watch game.coins, game.phase and game.progress in MPLAB. */
//     unsigned previous = 0, stable = 0;
// #endif
//     setup();
//
//     // Original startup order with a moderate speaker volume.
//     df_cmd(uart1_send, 0x06, 0, 18);
//     delay(100);
//     df_cmd(uart1_send, 0x07, 0, 1);
//     delay(100);
//     df_cmd(uart1_send, 0x12, 0, 1);
// #if MUSIC_ONLY
//     // Query without interrupting playback. Retry once if startup was slow.
//     delay(3000);
//     df_cmd(uart1_send, 0x42, 0, 0);
//     delay(500);
//     if (music_status == 0 || music_status == 0xffff) {
//         df_cmd(uart1_send, 0x12, 0, 1);
//     }
//     for (;;) {
//         delay(2000);
//         df_cmd(uart1_send, 0x42, 0, 0);
//     }
// #else
//     // Sound effects DFPlayer
//     df_cmd(uart2_send, 0x06, 0x00, 25);     // volume 25
//     delay(100);
//
//     game_reset(&game);
//     T1CON = 0;
//     T1CONbits.TCKPS = 2;  // 16 MHz / 64 = 250 kHz
//     PR1 = 250u * LEVEL_TICK_MS - 1u;
//     TMR1 = 0;
//     _T1IF = 0;
//     _T1IE = 1;
//     T1CONbits.TON = 1;
//
//     while (1) {
//         effects_service();
//         if (!pending_level_ticks) continue;
//         _T1IE = 0;
//         --pending_level_ticks;
//         _T1IE = 1;
//
//         /* Two matching samples debounce both edges without blocking UART2. */
//         unsigned raw = (!BTN_COIN ? 1u : 0u) | (!BTN_DAMAGE ? 2u : 0u)
//                      | (!BTN_LEVEL ? 4u : 0u);
//         unsigned pressed = 0;
//         if (raw == previous) {
//             pressed = raw & ~stable;
//             stable = raw;
//         }
//         previous = raw;
//         if (game.phase != GAME_RUNNING) {
//             if (pressed & 4u) {
//                 effects_reset();
//                 game_reset(&game);
//             }
//             continue;
//         }
//         /* RB2 fast-forwards to the next level during a live run. */
//         if (pressed & 4u) game.progress.ticks = LEVEL_TICKS - 1u;
//         GameCue cue = game_step(&game, (uint8_t)(pressed & 1u),
//                                 (pressed & 2u) != 0, false);
//         effects_request(cue);
//     }
// #endif
// }
//
