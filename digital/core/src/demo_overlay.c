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

void demo_overlay(const GameState *game, PlayerRef player) {
    glyph(6, 6, 074447, 210);  /* C */
    number(90, 6, game->coins);
    glyph(6, 20, 044447, 210); /* L */
    number(90, 20, game->progress.level);
    if (game->phase != GAME_RUNNING)
        glyph(46, 36, 055255, 30);
    for (uint16_t y = 54; y < SCREEN_HEIGHT - 2; ++y) {
        platform_set_pixel(26, y, 110, 110, 110);
        platform_set_pixel(74, y, 110, 110, 110);
    }
    for (uint8_t i = 0; i < MAX_OBJECTS; ++i) {
        const PhysicsObject *obj = physics_get_object_by_idx(i);
        if (!obj || obj->object.kind == TERRAIN) continue;
        int x = 47 + FP_TO_PX(obj->body.position.x);
        int y = (int)SCREEN_HEIGHT - 14 - FP_TO_PX(obj->body.position.z);
        if (x >= 0 && x <= 94 && y >= 50 && y <= (int)SCREEN_HEIGHT - 10)
            glyph((uint16_t)x, (uint16_t)y, 025552, obj->object.kind == PICKUP ? 220 : 0);
    }
    const PhysicsObject *p = physics_get_player_by_ref(player);
    if (p) {
        int x = 47 + FP_TO_PX(p->body.position.x);
        if (x >= 0 && x <= 94) glyph((uint16_t)x, SCREEN_HEIGHT - 14, 027772, 255);
    }
}
