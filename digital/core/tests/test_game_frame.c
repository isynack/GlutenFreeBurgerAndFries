#include "platform.h"
#include "audio.h"
#include "physics.h"
#include <assert.h>
#include <stdio.h>

static uint16_t clock_ms = 65520u;
static PlatformInput controls = {.l_stick_x = 512};
static unsigned sounds[5], pixels;

uint16_t platform_get_ticks(void) { return clock_ms; }
void platform_get_input(PlatformInput *input) { *input = controls; }
void platform_frame_end(void) {}
void platform_clear_screen(void) { pixels = 0; }
void platform_set_pixel(uint16_t x, uint16_t y, uint8_t r, uint8_t g, uint8_t b) {
    (void)r; (void)g; (void)b;
    assert(x < SCREEN_WIDTH && y < SCREEN_HEIGHT);
    ++pixels;
}
void platform_play_sound(uint8_t channel, uint8_t id) {
    assert(channel < AUDIO_CHANNELS && id < 5);
    ++sounds[id];
}
static void frames(unsigned count) {
    while (count--) {
        clock_ms = (uint16_t)(clock_ms + 160u);
        uint8_t result = core_frame();
        assert(result && pixels);
    }
}
int main(void) {
    init_core();
    frames(125);
    assert(sounds[SFX_COIN] && sounds[SFX_LEVEL] == 1);
    controls.l_stick_x = STICK_MAX;
    controls.buttons = BTN_USE;
    frames(13);
    assert(sounds[SFX_LOSE] == 1 && physics_get_scroll_speed() == 0);
    controls.l_stick_x = 512;
    controls.buttons = 0;
    frames(1);
    controls.buttons = BTN_USE;
    frames(1);
    assert(physics_get_scroll_speed() == 64);
    puts("frame integration passed");
}
