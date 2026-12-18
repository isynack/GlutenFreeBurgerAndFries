/*
 * File:   platform.c
 * Author: ijh
 *
 * Created on December 15, 2026, 6:46 PM
 */

#include "platform.h"
#include "audio.h"
#include "lib/button.h"
#include "lib/dfplayer.h"
#include "lib/iled.h"
#include "lib/joystick.h"
#include "lib/lcd.h"
#include "lib/tick.h"
#include "xc.h"
#include <stdint.h>

#if LCD_WIDTH != SCREEN_WIDTH || LCD_HEIGHT != SCREEN_HEIGHT
#error "LCD_ROTATION does not match SCREEN_WIDTH x SCREEN_HEIGHT"
#endif
#if LCD_COLOR_BITS != 16
#error "platform_draw_row() sends RGB565 words, needs LCD_COLOR_BITS 16"
#endif

/*
 * Frame stats:
 * Totals over the current report period, published once per second.
 * Phases are split at the frame hooks:
 *   logic  previous frame_end -> frame_begin  (input, game ticks)
 *   draw   frame_begin        -> frame_end    (projection, raster, row SPI)
 * Times are in whole ms from time_millis(), per-second totals average out.
 *
 * UART1 and UART2 belong to the DFPlayers. Inspect frame_stats in MPLAB
 * Watches. Rates and per-frame averages are in hundredths.
 */
typedef struct {
    uint32_t fps, windows, pixels, logic_ms, draw_ms, total_ms;
} FrameStats;
volatile FrameStats frame_stats;
#define STATS_PERIOD_MS 1000UL

static uint32_t g_stat_period_start; // start of the report period
static uint32_t g_stat_mark;         // end of the last measured phase
static uint16_t g_stat_frames;
static uint32_t g_stat_windows; // platform_draw_row() calls
static uint32_t g_stat_pixels;
static uint32_t g_stat_logic_ms, g_stat_draw_ms;

/* Add the time since the last mark to *total and move the mark */
static void stat_phase(uint32_t *total) {
    uint32_t now = time_millis();
    *total += now - g_stat_mark;
    g_stat_mark = now;
}

static uint32_t stat_avg(uint32_t total) {
    return total * 100UL / g_stat_frames;
}

static void stat_report(void) {
    uint32_t period = time_millis() - g_stat_period_start;
    frame_stats.fps = (uint32_t)g_stat_frames * 100000UL / period;
    frame_stats.windows = stat_avg(g_stat_windows);
    frame_stats.pixels = stat_avg(g_stat_pixels);
    frame_stats.logic_ms = stat_avg(g_stat_logic_ms);
    frame_stats.draw_ms = stat_avg(g_stat_draw_ms);
    frame_stats.total_ms = stat_avg(g_stat_logic_ms + g_stat_draw_ms);

    g_stat_frames = 0;
    g_stat_windows = 0;
    g_stat_pixels = 0;
    g_stat_logic_ms = 0;
    g_stat_draw_ms = 0;
    g_stat_period_start = time_millis();
}

void init_platform(void) {
    // LCD RAM has noise after init
    lcd_fill_rect(0, 0, LCD_WIDTH, LCD_HEIGHT, LCD_MAGENTA);

    g_stat_period_start = time_millis();
    g_stat_mark = g_stat_period_start;
    // iled_color_t wheel_color = iled_wheel(10);
    // iled_set(wheel_color.red, wheel_color.green, wheel_color.blue);
}

void platform_frame_begin(void) { stat_phase(&g_stat_logic_ms); }

void platform_draw_row(uint8_t y, uint8_t x0, uint8_t x1,
                       const uint16_t *line) {
    uint8_t w = (uint8_t)(x1 - x0 + 1);

    lcd_begin_pixels(x0, y, w, 1);
    lcd_write_pixels(&line[x0], w);
    lcd_end_pixels();

    g_stat_windows++;
    g_stat_pixels += w;
}

void platform_frame_end(void) {
    stat_phase(&g_stat_draw_ms);
    g_stat_frames++;

    if (time_millis() - g_stat_period_start >= STATS_PERIOD_MS) {
        stat_report();
        g_stat_mark =
            time_millis(); // keep reporting time out of the next logic
    }
}

uint16_t platform_get_ticks(void) { return (uint16_t)time_millis(); }

/* Convert the calibrated, centered ADC reading to the shared 0..1023 range. */
static uint16_t stick_value(int16_t offset) {
    int16_t value = offset + 512;
    if (value < 0)
        return 0;
    return value > 1023 ? 1023u : (uint16_t)value;
}

void platform_get_input(PlatformInput *input) {

    *input = (PlatformInput){0};
    input->l_stick_y = stick_value(joystick_x());
    input->l_stick_x = stick_value(joystick_y());

    // There is no right stick
    // input->r_stick_x = 0;
    // input->r_stick_y = 0;

    if (button_held(BUTTON_B1))
        input->buttons |= BTN_PAUSE;
    if (button_held(BUTTON_B2))
        input->buttons |= BTN_USE;
}

void platform_play_cue(GameCue cue) { platform_play_sound(0, cue_sound(cue)); }

void platform_play_sound(uint8_t channel, uint8_t sound_id) {
    (void)channel;
    switch (sound_id) {
    case SFX_COIN:
        dfplayer_effect(CUE_COIN);
        break;
    case SFX_LOSE:
        dfplayer_effect(CUE_DEATH);
        break;
    case SFX_LEVEL:
        dfplayer_effect(CUE_LEVEL);
        break;
    default:
        break;
    }
}

void platform_music(bool play) {
    if (play)
        dfplayer_music_restart();
    else
        dfplayer_music_stop();
}

void platform_music_pause(bool paused) {
    if (paused)
        dfplayer_music_pause();
    else
        dfplayer_music_resume();
}

/* Both UARTs carry DFPlayer binary packets. Inspect the latest message in
 * MPLAB Watches without injecting diagnostic bytes into the soundtrack. */
volatile char platform_debug_line[64];

void platform_puts(const char *s) {
    unsigned i = 0;
    while (i < sizeof platform_debug_line - 1 && s[i]) {
        platform_debug_line[i] = s[i];
        ++i;
    }
    platform_debug_line[i] = 0;
}
