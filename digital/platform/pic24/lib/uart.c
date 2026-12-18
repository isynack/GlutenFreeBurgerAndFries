/*
 * File:   uart.c
 * Author: ijh
 *
 * Created on December 15, 2026, 8:08 PM
 */

#include "uart.h"
#include "clock.h"
#include "pps.h"
#include "xc.h"

/* Pin configurations */
#define UART_TX_LAT LATBbits.LATB12
#define UART_TX_TRIS TRISBbits.TRISB12
#define UART_TX_PCFG AD1PCFGbits.PCFG12 // RB12 is also AN12
#define UART_RX_TRIS TRISBbits.TRISB13
#define UART_RX_PCFG AD1PCFGbits.PCFG11 // RB13 is also AN11
#define UART_RX_RP 13                   // U1RX on RP13

/* Baud rate with BRGH = 1: baud = FCY / (4 * (BRG + 1)), rounded */
#define UART_BRG ((FCY + 2 * UART_BAUD) / (4 * UART_BAUD) - 1)

void init_uart(void) {
    UART_TX_PCFG = 1; // digital
    UART_RX_PCFG = 1;
    UART_TX_LAT = 1; // U1TX idles high
    UART_TX_TRIS = 0;
    UART_RX_TRIS = 1;

    pps_unlock();
    RPOR6bits.RP12R = PPS_OUT_U1TX; // RP12 is U1TX
    RPINR18bits.U1RXR = UART_RX_RP; // U1RX reads RP13
    pps_lock();

    U1MODE = 0;          // 8N1, no flow control
    U1MODEbits.BRGH = 1; // high speed, 4 clocks per bit
    U1BRG = (uint16_t)UART_BRG;
    U1MODEbits.UARTEN = 1;
    U1STAbits.UTXEN = 1; // enable transmit
}

void uart_putc(char c) {
    while (U1STAbits.UTXBF) // wait for space in the transmit buffer
        ;
    U1TXREG = (uint16_t)c;
}

void uart_puts(const char *s) {
    while (*s)
        uart_putc(*s++);
}

void uart_put_u32(uint32_t v) {
    char buf[10]; // max 10 digits for uint32_t
    uint8_t n = 0;
    do {
        buf[n++] = (char)('0' + (v % 10UL)); // least significant digit first
        v /= 10UL;
    } while (v);
    while (n)
        uart_putc(buf[--n]);
}

void uart_put_fixed2(uint32_t cv) {
    uart_put_u32(cv / 100UL);
    uart_putc('.');
    uart_putc((char)('0' + (cv / 10UL) % 10UL));
    uart_putc((char)('0' + cv % 10UL));
}

int16_t uart_getc(void) {
    if (U1STAbits.OERR)
        U1STAbits.OERR = 0; // receive stops until the overrun is cleared
    if (!U1STAbits.URXDA)
        return -1;
    return (int16_t)(U1RXREG & 0xFF);
}
