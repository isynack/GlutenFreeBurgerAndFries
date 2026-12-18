#include "demo_course.h"
#include "platform.h"

/* Compact 3x5 digits and icons for the test course. Each dot is 2x2 pixels,
 * so a glyph at (x, y) covers rows y .. y + 9. Draws only row ry of it. */
static void glyph(uint8_t ry, uint16_t *line, uint16_t x, uint16_t y,
                  uint16_t bits, uint8_t green) {
    if (ry < y || ry >= y + 10u)
        return;
    uint16_t row = (uint16_t)((ry - y) / 2u);
    uint16_t color = rgb888_to_rgb_565(255, green, 40);
    for (uint16_t col = 0; col < 3; ++col)
        if (bits & (1u << (14u - (row * 3u + col)))) {
            line[x + 2u*col] = color;
            line[x + 2u*col + 1u] = color;
        }
}

static void number(uint8_t ry, uint16_t *line, uint16_t x, uint16_t y,
                   uint32_t n) {
    static const uint16_t digits[] = {075557,026227,071747,071717,055711,
                                      074717,074757,071111,075757,075717};
    do {
        glyph(ry, line, x, y, digits[n % 10u], 230);
        x = (uint16_t)(x - 8u);
        n /= 10u;
    } while (n);
}

void demo_overlay_row(const GameState *game, uint8_t y, uint16_t *line) {
    glyph(y, line, 5, 5, 074447, 210);
    number(y, line, 87, 5, game->coins);
    glyph(y, line, 105, 5, 044447, 210);
    number(y, line, 149, 5, game->progress.level);
    if (game->phase == GAME_PAUSED) {
        glyph(y, line, 71, 35, 066666, 240);
        glyph(y, line, 81, 35, 066666, 240);
    }
}

/* Big red GAME OVER, drawn after the death inversion so it stays red.
 * Each dot is 4x4 pixels: letters are 12x20 at a 16 px pitch. */
void demo_game_over_row(uint8_t y, uint16_t *line) {
    static const uint16_t text[] = {074557, 075755, 057755, 074747, 0,
                                    075557, 055552, 074747, 075655};
    enum { DOT = 4, TOP = 54, LEFT = 10, PITCH = 16 };
    if (y < TOP || y >= TOP + 5 * DOT)
        return;
    uint16_t row = (uint16_t)((y - TOP) / DOT);
    uint16_t red = rgb888_to_rgb_565(0, 0, 255); /* panel shows R and B swapped */
    for (uint16_t i = 0; i < sizeof text / sizeof text[0]; ++i)
        for (uint16_t col = 0; col < 3; ++col)
            if (text[i] & (1u << (14u - (row * 3u + col))))
                for (uint16_t k = 0; k < DOT; ++k)
                    line[LEFT + PITCH * i + DOT * col + k] = red;
}
