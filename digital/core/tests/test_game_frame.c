#include "audio.h"
#include "demo_course.h"
#include "physics.h"
#include "platform.h"
#include <assert.h>
#include <stdio.h>

static uint16_t clock_ms = 65520u;
static PlatformInput controls = {.l_stick_x = 512};
static unsigned ball_pixels, ball_x;
static unsigned sounds[5], pixels;

uint16_t platform_get_ticks(void) { return clock_ms; }
void platform_get_input(PlatformInput *input) { *input = controls; }
void platform_frame_end(void) {}
void platform_frame_begin(void) { pixels = ball_pixels = ball_x = 0; }
void platform_draw_row(uint8_t y, uint8_t x0, uint8_t x1,
                       const uint16_t *line) {
    assert(x0 <= x1 && x1 < SCREEN_WIDTH && y < SCREEN_HEIGHT);
    for (unsigned x = x0; x <= x1; ++x) {
        /* Ball facets are r 30, b 250: 3 and 31 in RGB565. */
        if ((line[x] >> 11) == 3 && (line[x] & 31u) == 31) {
            ++ball_pixels;
            ball_x += x;
        }
        ++pixels;
    }
}
void platform_play_cue(GameCue cue) { sound_play(cue_sound(cue)); }
void platform_music(bool play) { (void)play; }
void platform_music_pause(bool paused) { (void)paused; }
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
    controls.buttons = BTN_PAUSE;
    assert(core_frame()); /* No time elapsed. */
    assert(demo_state()->phase == GAME_PAUSED);
    demo_request(DEMO_COIN);
    demo_request(DEMO_LEVEL);
    frames(3); /* Holding pause cannot unpause or advance the clock. */
    controls.buttons = 0;
    frames(1);
    assert(demo_state()->phase == GAME_PAUSED && demo_state()->coins == 0);
    assert(demo_state()->progress.ticks == 0 &&
           demo_state()->progress.level == 1);
    controls.buttons = BTN_PAUSE;
    frames(1);
    assert(demo_state()->phase == GAME_RUNNING &&
           demo_state()->progress.ticks == 0);
    controls.buttons = 0;
    /* Nothing is steered: the first platform is long enough to sit on. */
    frames(3);
    demo_request(DEMO_COIN);
    frames(1);
    demo_request(DEMO_LEVEL);
    frames(1);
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
    controls.buttons = 0;
    demo_request(DEMO_COIN);
    frames(1);
    /* The requested coin, plus any the ball happened to roll over */
    assert(demo_state()->coins >= 1);
    demo_request(DEMO_LEVEL);
    frames(1);
    assert(demo_state()->progress.level == 2);
    assert(physics_get_scroll_speed() == LEVEL_BASE_SPEED + LEVEL_SPEED_STEP);
    demo_request(DEMO_DEATH);
    frames(1);
    assert(demo_state()->phase == GAME_BARRIER &&
           physics_get_scroll_speed() == 0);
    uint32_t kept = demo_state()->coins;
    demo_request(DEMO_COIN);
    demo_request(DEMO_LEVEL);
    frames(1);
    assert(demo_state()->coins == kept && demo_state()->progress.level == 2);
    demo_request(DEMO_RESTART);
    frames(1);
    assert(demo_state()->phase == GAME_RUNNING && demo_state()->coins == 0);
    assert(demo_state()->progress.level == 1);
    assert(ball_pixels > 0);
    unsigned center = ball_x / ball_pixels;
    controls.l_stick_x = STICK_MAX;
    frames(1);
    assert(ball_pixels > 0 && ball_x / ball_pixels < center);
    puts("frame integration passed");
}
