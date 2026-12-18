#include "demo_course.h"
#include "platform.h"
#include <assert.h>
#include <stdio.h>

static uint16_t now, buttons;
static unsigned gold, blue, rows;
static uint16_t road_sample;

uint16_t platform_get_ticks(void) { return now; }
void platform_get_input(PlatformInput *in) {
    *in = (PlatformInput){.l_stick_x = 512, .buttons = buttons};
}
void platform_frame_begin(void) { gold = blue = rows = 0; }
void platform_draw_row(uint8_t y, uint8_t first, uint8_t last,
                       const uint16_t *line) {
    assert(y < SCREEN_HEIGHT && first <= last && last < SCREEN_WIDTH);
    ++rows;
    if (y == 106) road_sample = line[58];
    for (unsigned x = first; x <= last; ++x) {
        if (line[x] == 0xfe8b) ++gold;
        if ((line[x] >> 11) == 3 && (line[x] & 31u) == 31) ++blue;
    }
}
void platform_frame_end(void) {}
void platform_play_cue(GameCue cue) { (void)cue; }
void platform_music(bool play) { (void)play; }
void platform_music_pause(bool paused) { (void)paused; }

static void frame(uint16_t input) {
    buttons = input;
    now = (uint16_t)(now + LEVEL_TICK_MS);
    assert(core_frame());
    assert(rows == SCREEN_HEIGHT);
}

int main(void) {
    init_core();
    bool ramp = false;
    uint16_t flat = 0;
    for (int tick = 1; tick <= 250; ++tick) {
        frame(0);
        assert(demo_state()->phase == GAME_RUNNING && blue);
        if (tick == 10) flat = road_sample;
        if (tick == 208) assert(road_sample != flat);
        if (tick >= 120 && tick < 190 && gold) ramp = true;
        if (tick == 200) {
            uint16_t phase = demo_terrain_phase();
            frame(BTN_PAUSE);
            frame(0);
            frame(BTN_PAUSE);
            assert(demo_terrain_phase() == phase);
        }
    }
    assert(ramp && demo_state()->coins == 5);
    demo_request(DEMO_DEATH);
    frame(0);
    frame(BTN_USE);
    assert(demo_terrain_phase() == 0 && demo_state()->coins == 0);
    puts("Terrain frame, pause, scoring and restart passed");
    return 0;
}
