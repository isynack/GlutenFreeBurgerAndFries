#include "backdrop.h"
#include "platform.h"

#define CENTER ((int)SCREEN_WIDTH / 2)
#define MIN_SPACING 2048u // narrower grid cells than 8 px are noise
#define GLOW_ROWS 6

void backdrop_row(uint16_t *line, uint8_t dist, uint8_t hline,
                  uint16_t spacing) {
    uint16_t bg = rgb888_to_rgb_565(0, 0, 10);
    uint16_t neon = dist < GLOW_ROWS ? rgb888_to_rgb_565(170, 230, 255)
                                     : rgb888_to_rgb_565(40, 110, 255);
    uint8_t vlines = spacing >= MIN_SPACING;
    // Phase of column CENTER + i in 1/256 pixel
    // Vertical lines go out from from the middle.
    // The grid is symmetric and one half is mirrored.
    uint16_t phase = 0;
    for (int i = 0; i <= CENTER; ++i) {
        uint16_t c = hline || (vlines && phase < 256) ? neon : bg;
        if (CENTER + i < (int)SCREEN_WIDTH)
            line[CENTER + i] = c;
        line[CENTER - i] = c;
        if (vlines) {
            phase = (uint16_t)(phase + 256);
            if (phase >= spacing)
                phase = (uint16_t)(phase - spacing);
        }
    }
}
