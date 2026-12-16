/*
 * File:   delay.h
 * Author: abdis
 *
 * Created on December 4, 2026, 12:09 PM
 */

#ifndef DELAY_H
#define DELAY_H

#include <libpic30.h>

#define delay1ms() __delay32(16000UL)   // 1 ms at Fcy = 16 MHz

#endif
