/*
 * File:   pps.h
 * Author: ijh
 *
 * Created on December 16, 2026
 *
 * Peripheral Pin Select helpers. IOL1WAY = OFF in main.c allows more than
 * one unlock, so each module maps its own pins in its init.
 *
 * Pins: none.
 */

#ifndef PPS_H
#define PPS_H

#include "xc.h"

/* Output function codes for RPORx.RPnR (datasheet table 10-3) */
#define PPS_OUT_U1TX 3
#define PPS_OUT_SDO1 7
#define PPS_OUT_SCK1OUT 8
#define PPS_OUT_OC1 18

#define OSCCON_IOLOCK 0x40 // OSCCON bit 6, locks RPINR/RPOR

/**
 * @brief Unlock the RPINR and RPOR registers.
 */
static inline void pps_unlock(void) {
    __builtin_write_OSCCONL(OSCCON & ~OSCCON_IOLOCK);
}

/**
 * @brief Lock the RPINR and RPOR registers.
 */
static inline void pps_lock(void) {
    __builtin_write_OSCCONL(OSCCON | OSCCON_IOLOCK);
}

#endif /* PPS_H */
