#include "demo_course.h"
#include "platform.h"

/* Compact 3x5 digits and icons for the test course. */
static void glyph(uint16_t x, uint16_t y, uint16_t bits, uint8_t green) {
    for (uint16_t i = 0; i < 15; ++i)
        if (bits & (1u << (14u - i)))
            for (uint16_t j = 0; j < 4; ++j)
                platform_set_pixel((uint16_t)(x + 2u*(i%3u) + j%2u),
                                   (uint16_t)(y + 2u*(i/3u) + j/2u), 255, green, 40);
}

static void number(uint16_t x, uint16_t y, uint32_t n) {
    static const uint16_t digits[] = {075557,026227,071747,071717,055711,
                                      074717,074757,071111,075757,075717};
    do {
        glyph(x, y, digits[n % 10u], 230);
        x = (uint16_t)(x - 8u);
        n /= 10u;
    } while (n);
}

void demo_overlay(const GameState *game) {
    glyph(5, 5, 074447, 210);
    number(87, 5, game->coins);
    glyph(105, 5, 044447, 210);
    number(149, 5, game->progress.level);
    if (game->phase == GAME_PAUSED) {
        glyph(71, 35, 066666, 240);
        glyph(81, 35, 066666, 240);
    } else if (game->phase != GAME_RUNNING) glyph(77, 36, 055255, 30);
}
