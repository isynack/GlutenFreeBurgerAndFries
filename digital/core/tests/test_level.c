#include "audio.h"
#include "level_progress.h"
#include "platform.h"
#include <assert.h>

void platform_play_sound(uint8_t channel, uint8_t sound_id) {
    core_audio_start(channel, sound_id);
}

int main(void) {
    LevelProgress p;
    level_reset(&p);
    for (unsigned level = 1; level <= 55; ++level) {
        assert(p.level == level);
        assert(p.speed == (level < 48 ? 64 + 8 * ((int)level / 3) : 192));
        for (unsigned i = 1; i <= 1250; ++i) {
            bool changed = level_tick(&p);
            assert(changed == (i == 1250));
        }
    }
    level_reset(&p);
    assert(p.level == 1 && p.speed == 64 && p.ticks == 0);

    sound_play(SFX_LEVEL);
    unsigned edges = 0;
    uint8_t last = 88;
    for (unsigned i = 1; i <= 3200; ++i) {
        uint8_t sample = core_audio_next_sample();
        assert(sample == 88 || sample == 168);
        if (sample != last) ++edges;
        last = sample;
        if (i == 800) assert(edges == 100);
        if (i == 1600) assert(edges == 233);
    }
    assert(edges == 633);
    assert(core_audio_next_sample() == 128);
    return 0;
}
