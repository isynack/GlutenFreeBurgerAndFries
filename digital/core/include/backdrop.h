/*
 * Static neon grid backdrop: a perspective grid floor under the horizon and
 * its mirror image as a ceiling above it, meeting in a bright glow.
 * Per pixel it is a compare and an add, so it is cheap for the PIC.
 */
#ifndef BACKDROP_H
#define BACKDROP_H
#include <stdint.h>

/*
 * Fill a whole row (the models are drawn over it).
 *
 * @param line Row of SCREEN_WIDTH RGB565 pixels
 * @param dist Rows between this row's floor (or mirrored ceiling) row and
 *        the horizon, used to fade the lines with distance
 * @param hline Nonzero when a grid line crosses this row
 * @param spacing Grid line spacing across the row in 1/256 pixel. Vertical
 *        lines are skipped when it is too small to read.
 */
void backdrop_row(uint16_t *line, uint8_t dist, uint8_t hline,
                  uint16_t spacing);

#endif
