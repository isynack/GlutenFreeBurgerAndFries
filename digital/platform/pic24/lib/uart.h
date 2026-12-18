/*
 * File:   uart.h
 * Author: ijh
 *
 * Created on December 16, 2026
 *
 * UART1 debug serial port, 8N1, polled.
 *
 * Pins (28-pin DIP):
 *   RB12 / RP12  (pin 23)  U1TX, output
 *   RB13 / RP13  (pin 24)  U1RX, input
 *
 * Peripherals: UART1.
 */

#ifndef UART_H
#define UART_H

#include <stdint.h>

#ifndef UART_BAUD
#define UART_BAUD 115200UL // 114,286 actual (-0.8%) at 16 MIPS
#endif

/**
 * @brief Map U1TX and U1RX and enable UART1.
 *
 * Call after init_clock().
 */
void init_uart(void);

/**
 * @brief Send one character and block while the transmit buffer is full.
 *
 * @param c Character to send.
 */
void uart_putc(char c);

/**
 * @brief Send a null-terminated string.
 *
 * @param s String to send.
 */
void uart_puts(const char *s);

/**
 * @brief Send an unsigned value in decimal.
 *
 * @param v Value to send.
 */
void uart_put_u32(uint32_t v);

/**
 * @brief Send a value in hundredths as "x.xx".
 *
 * @param cv Value * 100 (2437 sends "24.37").
 */
void uart_put_fixed2(uint32_t cv);

/**
 * @brief Read one character if available.
 *
 * Clears overrun first where lost bytes are dropped.
 *
 * @return Character (0-255), or -1 if none.
 */
int16_t uart_getc(void);

#endif /* UART_H */
