/*
 * File:   platform.c
 * Author: ijh
 *
 * Created on December 15, 2026, 6:46 PM
 */

#include "platform.h"
#include "lib/dfplayer.h"
#include "lib/tick.h"
#include "audio.h"
#include "lib/button.h"
#include "lib/iled.h"
#include "lib/joystick.h"
#include "lib/lcd.h"
#include "xc.h"
#include <stdbool.h>
#include <stdint.h>

#if LCD_WIDTH != SCREEN_WIDTH || LCD_HEIGHT != SCREEN_HEIGHT
#error "LCD_ROTATION does not match SCREEN_WIDTH x SCREEN_HEIGHT"
#endif
#if LCD_COLOR_BITS != 16
#error "platform_set_pixel() sends single pixels, needs LCD_COLOR_BITS 16"
#endif

/*
 * Pixel run:
 * No framebuffer bc it cannot fit in 8 KB RAM
 * Pixels go straight to the LCD!
 * A pixel right of the previous one is added to the open window,
 * otherwise a new window opens
 * from that pixel to the end of the row.
 */
static bool g_run_open;
static uint8_t g_run_x0;         // first pixel of the open run
static uint8_t g_run_x, g_run_y; // next pixel position in the open run

/*
 * Dirty area:
 * Bounding box of every run drawn since the last clear.
 * Clearing only this box instead of the full screen saves SPI time,
 * a full clear is 41 ms at 8 MHz.
 * Starts as the full screen since LCD RAM holds noise after init.
 */
static bool g_dirty = true;
static uint8_t g_dirty_x0 = 0, g_dirty_y0 = 0;
static uint8_t g_dirty_x1 = LCD_WIDTH - 1, g_dirty_y1 = LCD_HEIGHT - 1;

/* UART1 and UART2 belong to the DFPlayers. Inspect frame_stats in MPLAB
 * Watches. Rates and per-frame averages are in hundredths, as in the
 * serial report. The full-screen runway skips the optional clear phase. */
typedef struct {
    uint32_t fps, windows, pixels, logic_ms, clear_ms, draw_ms, total_ms;
} FrameStats;
volatile FrameStats frame_stats;
#define STATS_PERIOD_MS 1000UL

static uint32_t g_stat_period_start; // start of the report period
static uint32_t g_stat_mark;         // end of the last measured phase
static uint16_t g_stat_frames;
static uint32_t g_stat_windows; // lcd_begin_pixels() calls
static uint32_t g_stat_pixels;
static uint32_t g_stat_logic_ms, g_stat_clear_ms, g_stat_draw_ms;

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
    frame_stats.clear_ms = stat_avg(g_stat_clear_ms);
    frame_stats.draw_ms = stat_avg(g_stat_draw_ms);
    frame_stats.total_ms = stat_avg(g_stat_logic_ms + g_stat_clear_ms + g_stat_draw_ms);

    g_stat_frames = 0;
    g_stat_windows = 0;
    g_stat_pixels = 0;
    g_stat_logic_ms = 0;
    g_stat_clear_ms = 0;
    g_stat_draw_ms = 0;
    g_stat_period_start = time_millis();
}

/* Grow the dirty area to cover row y from x0 to x1 */
static void mark_dirty(uint8_t x0, uint8_t x1, uint8_t y) {
    if (!g_dirty) {
        g_dirty_x0 = x0;
        g_dirty_x1 = x1;
        g_dirty_y0 = y;
        g_dirty_y1 = y;
        g_dirty = true;
        return;
    }
    if (x0 < g_dirty_x0)
        g_dirty_x0 = x0;
    if (x1 > g_dirty_x1)
        g_dirty_x1 = x1;
    if (y < g_dirty_y0)
        g_dirty_y0 = y;
    if (y > g_dirty_y1)
        g_dirty_y1 = y;
}

/* Close the open run, if any */
static void end_run(void) {
    if (g_run_open) {
        lcd_end_pixels();
        mark_dirty(g_run_x0, (uint8_t)(g_run_x - 1), g_run_y);
        g_run_open = false;
    }
}

void init_platform(void) {
    g_stat_period_start = time_millis();
    g_stat_mark = g_stat_period_start;
    // iled_color_t wheel_color = iled_wheel(10);
    // iled_set(wheel_color.red, wheel_color.green, wheel_color.blue);
}

void platform_frame_begin(void) { stat_phase(&g_stat_logic_ms); }

void platform_set_pixel(uint16_t x, uint16_t y, uint8_t r, uint8_t g,
                        uint8_t b) {
    uint16_t color = rgb888_to_rgb_565(r, g, b);

    if (!g_run_open || x != g_run_x || y != g_run_y) {
        end_run();
        lcd_begin_pixels((uint8_t)x, (uint8_t)y, (uint8_t)(LCD_WIDTH - x), 1);
        g_run_x0 = (uint8_t)x;
        g_run_open = true;
        g_stat_windows++;
    }
    lcd_write_pixels(&color, 1);
    g_run_x = (uint8_t)(x + 1);
    g_run_y = (uint8_t)y;

    g_stat_pixels++;
}

void platform_clear_screen() {
    end_run();
    if (!g_dirty)
        return; // nothing drawn since the last clear

    lcd_fill_rect(g_dirty_x0, g_dirty_y0,
                  (uint8_t)(g_dirty_x1 - g_dirty_x0 + 1),
                  (uint8_t)(g_dirty_y1 - g_dirty_y0 + 1), LCD_BLACK);
    g_dirty = false;
    stat_phase(&g_stat_clear_ms);
}

void platform_frame_end(void) {
    end_run();
    stat_phase(&g_stat_draw_ms);
    g_stat_frames++;

    if (time_millis() - g_stat_period_start >= STATS_PERIOD_MS) {
        stat_report();
        g_stat_mark = time_millis(); // keep reporting time out of the next logic
    }
}

uint16_t platform_course_seed(void) {
    /* Mix sub-millisecond timing with the low bits of the ADC readings. */
    return (uint16_t)(time_millis() ^ TMR1 ^ (joystick_raw_x() << 6) ^ joystick_raw_y());
}

uint16_t platform_get_ticks(void) { return (uint16_t)time_millis(); }

/* Convert the calibrated, centered ADC reading to the shared 0..1023 range. */
static uint16_t stick_value(int16_t offset) {
    int16_t value = offset + 512;
    if (value < 0) return 0;
    return value > 1023 ? 1023u : (uint16_t)value;
}

void platform_get_input(PlatformInput *input) {

    *input = (PlatformInput){0};
    input->l_stick_x = stick_value(joystick_x());
    input->l_stick_y = stick_value(joystick_y());

    // There is no right stick
    // input->r_stick_x = 0;
    // input->r_stick_y = 0;

    if (button_held(BUTTON_B1))
        input->buttons |= BTN_PAUSE;
    if (button_held(BUTTON_B2))
        input->buttons |= BTN_USE;
}

void platform_play_cue(GameCue cue) {
    platform_play_sound(0, cue_sound(cue));
}

void platform_play_sound(uint8_t channel, uint8_t sound_id) {
    (void)channel;
    switch (sound_id) {
    case SFX_COIN:  dfplayer_effect(CUE_COIN); break;
    case SFX_LOSE:  dfplayer_effect(CUE_DEATH); break;
    case SFX_LEVEL: dfplayer_effect(CUE_LEVEL); break;
    default: break;
    }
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
