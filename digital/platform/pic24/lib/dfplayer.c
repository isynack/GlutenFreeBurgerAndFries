#include "dfplayer.h"
#include "clock.h"
#include <libpic30.h>
#include <xc.h>

/* Both players use 9600 8N1. The final byte before 0xef is the low
 * checksum byte. UART2 sends one complete MP3-folder command per cue. */
static volatile uint8_t packet[10] = {0x7e, 0xff, 6, 0x12, 0, 0, 0, 0, 0, 0xef};
static volatile uint8_t cursor = 10;
static GameCue waiting;

void dfplayer_effect(GameCue cue) {
    if (cue == CUE_DEATH || (cue == CUE_LEVEL && waiting != CUE_DEATH) ||
        waiting == CUE_NONE)
        waiting = cue;
}

static void effects_service(void) {
    if (cursor == sizeof packet && waiting != CUE_NONE) {
        packet[6] = (uint8_t)waiting;
        uint16_t sum = (uint16_t)(0u - (0xffu + 6u + 0x12u + packet[6]));
        packet[7] = (uint8_t)(sum >> 8);
        packet[8] = (uint8_t)sum;
        cursor = 0;
        waiting = CUE_NONE;
        // Keep the packet contiguous even when drawing a slow LCD frame.
        _U2TXIF = 1;
        _U2TXIE = 1;
    }
}

void __attribute__((interrupt, no_auto_psv)) _U2TXInterrupt(void) {
    _U2TXIF = 0;
    while (cursor < sizeof packet && !U2STAbits.UTXBF)
        U2TXREG = packet[cursor++];
    if (cursor == sizeof packet)
        _U2TXIE = 0;
}

enum { MUSIC_NONE, MUSIC_STOP, MUSIC_RESTART, MUSIC_PAUSE, MUSIC_RESUME };
static volatile uint8_t music_request;
static bool music_stopped;

void dfplayer_music_stop(void) { music_request = MUSIC_STOP; }
void dfplayer_music_restart(void) { music_request = MUSIC_RESTART; }
void dfplayer_music_pause(void) { music_request = MUSIC_PAUSE; }
void dfplayer_music_resume(void) { music_request = MUSIC_RESUME; }

typedef struct {
    unsigned char data[10], used;
} Receiver;

static Receiver music_rx, effects_rx;
volatile uint16_t music_track = 1, music_count, music_finished,
                  effects_finished;
volatile uint16_t music_error, effects_error;
static volatile uint16_t finish_guard;
static volatile uint16_t next_command;
static uint16_t query_delay;

static void send_byte(unsigned char uart, unsigned char value) {
    if (uart == 1) {
        while (U1STAbits.UTXBF) {
        }
        U1TXREG = value;
    } else {
        while (U2STAbits.UTXBF) {
        }
        U2TXREG = value;
    }
}

static void command(unsigned char uart, unsigned char cmd, uint16_t value) {
    unsigned char hi = value >> 8, lo = value & 255;
    uint16_t sum = 0u - (0xffu + 6u + cmd + hi + lo);
    unsigned char packet[] = {0x7e, 0xff, 6,        cmd,       0,
                              hi,   lo,   sum >> 8, sum & 255, 0xef};
    for (unsigned i = 0; i < sizeof packet; ++i)
        send_byte(uart, packet[i]);
}

static void handle_reply(Receiver *rx, unsigned char cmd, uint16_t value) {
    if (rx == &effects_rx) {
        if (cmd == 0x3d)
            ++effects_finished;
        if (cmd == 0x40)
            effects_error = value;
        return;
    }
    if (cmd == 0x40)
        music_error = value;
    // The music card should contain only consecutive /MP3/NNNN.mp3 files.
    if (cmd == 0x48 && value && value <= 3000)
        music_count = value;
    if (cmd != 0x3d || finish_guard)
        return;
    ++music_finished;
    finish_guard = 500; // Some players report the same finish twice.
    if (music_count) {
        music_track = music_track >= music_count ? 1 : music_track + 1;
        next_command = 0x12;
    } else {
        music_track = 0; // Unknown index. Let the module select the next file.
        next_command = 0x01;
    }
}

static void receive_byte(Receiver *rx, unsigned char b) {
    unsigned char *p = rx->data;
    if (!rx->used && b != 0x7e)
        return;
    p[rx->used++] = b;
    if (rx->used < sizeof rx->data)
        return;
    uint16_t sum = ((uint16_t)p[7] << 8) | p[8];
    for (unsigned i = 1; i <= 6; ++i)
        sum += p[i];
    if (p[1] == 0xff && p[2] == 6 && !sum && b == 0xef) {
        rx->used = 0;
        handle_reply(rx, p[3], ((uint16_t)p[5] << 8) | p[6]);
        return;
    }
    // Preserve a partial packet after noise or a dropped byte.
    unsigned start = 1;
    while (start < 10 && p[start] != 0x7e)
        ++start;
    rx->used = 0;
    while (start < 10)
        p[rx->used++] = p[start++];
}

// A full reply is longer than the UART FIFO. Drain it even during LCD draws.
// Only the foreground sends commands.
void __attribute__((interrupt, no_auto_psv)) _U1RXInterrupt(void) {
    _U1RXIF = 0;
    if (U1STAbits.OERR) {
        U1STAbits.OERR = 0;
        music_rx.used = 0;
    }
    while (U1STAbits.URXDA)
        receive_byte(&music_rx, U1RXREG);
}

void __attribute__((interrupt, no_auto_psv)) _U2RXInterrupt(void) {
    _U2RXIF = 0;
    if (U2STAbits.OERR) {
        U2STAbits.OERR = 0;
        effects_rx.used = 0;
    }
    while (U2STAbits.URXDA)
        receive_byte(&effects_rx, U2RXREG);
}

void dfplayer_init(void) {
    AD1PCFGbits.PCFG10 = AD1PCFGbits.PCFG9 = 1;
    AD1PCFGbits.PCFG4 = AD1PCFGbits.PCFG5 = 1;
    LATBbits.LATB14 = LATBbits.LATB2 = 1;
    TRISBbits.TRISB14 = TRISBbits.TRISB2 = 0;
    TRISBbits.TRISB15 = TRISBbits.TRISB3 = 1;
    __builtin_write_OSCCONL(OSCCON & 0xbf);
    RPOR7bits.RP14R = 3;    // 25 -> music RX
    RPINR18bits.U1RXR = 15; // 26 <- music TX
    RPOR1bits.RP2R = 5;     // 6 -> effects RX
    RPINR19bits.U2RXR = 3;  // 7 <- effects TX
    __builtin_write_OSCCONL(OSCCON | 0x40);

    U1MODE = U2MODE = 0;
    U1STA = U2STA = 0;
    U1BRG = U2BRG = 103;
    _U1RXIF = _U2RXIF = 0;
    _U1RXIE = _U2RXIE = 1;
    U1MODEbits.UARTEN = U2MODEbits.UARTEN = 1;
    U1STAbits.UTXEN = U2STAbits.UTXEN = 1;

    __delay_ms(3000);
    command(1, 0x06, 15);
    command(2, 0x06, 12);
    __delay_ms(100);
    command(1, 0x07, 1);
    __delay_ms(100);
    command(1, 0x12, 1);
    query_delay = 500;
}

void dfplayer_service(uint16_t elapsed_ms) {
    uint8_t req = music_request;
    music_request = MUSIC_NONE;
    _U1RXIE = 0;
    uint16_t cmd = next_command;
    next_command = 0;
    if (req == MUSIC_STOP)
        music_stopped = true;
    else if (req == MUSIC_RESTART) {
        music_stopped = false;
        music_track = 1;
        finish_guard = 0;
        cmd = 0x12;
    }
    if (music_stopped) {
        cmd = 0; // Ignore a finish reply that arrived after the stop.
        if (req == MUSIC_PAUSE || req == MUSIC_RESUME)
            req = MUSIC_NONE;
    }
    uint16_t track = music_track;
    if (!cmd)
        finish_guard =
            elapsed_ms >= finish_guard ? 0 : finish_guard - elapsed_ms;
    _U1RXIE = 1;
    if (req == MUSIC_STOP) {
        command(1, 0x16, 0);
    } else if (req == MUSIC_PAUSE) {
        command(1, 0x0e, 0);
    } else if (req == MUSIC_RESUME) {
        command(1, 0x0d, 0);
    } else if (cmd) {
        command(1, cmd, track);
    } else if (query_delay) {
        query_delay = elapsed_ms >= query_delay ? 0 : query_delay - elapsed_ms;
        if (!query_delay)
            command(1, 0x48, 0);
    }
    effects_service();
}
