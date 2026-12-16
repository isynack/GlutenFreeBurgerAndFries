; File:   iled.s
; Author: ijh
;
; Created on December 15, 2026, 8:45 PM
;
; iLED bit routines for the data line on RA4 (pin 12). Timings assume
; FCY = 16 MHz (62.5 ns per cycle). bset/bclr only change RA4.

.include "xc.inc"
.text
.global _iled_write_0, _iled_write_1

; Write a 0 to the iLED according to its spec
_iled_write_0:
    bset LATA, #LATA4
    repeat #3
    nop ; 6 cycles total = 375ns (target 350ns)
    bclr LATA, #LATA4
    repeat #5
    nop
    return ; 3 cycles = 11 cycles + 2 from rcall = 13 cycles = 812.5ns (target 800ns)

; Write a 1 to the iLED according to its spec
_iled_write_1:
    bset LATA, #LATA4
    repeat #8
    nop ; 11 cycles total = 687.5ns (target 700ns)
    bclr LATA, #LATA4
    repeat #2
    nop
    return ; 3 cycles = 8 cycles + 2 from rcall = 10 cycles = 625ns (target 600ns)
