/*
 * File:   platform.c
 * Author: ijh
 *
 * Created on December 15, 2026, 6:46 PM
 */

#include "platform.h"
#include "lib/button.h"
#include "lib/iled.h"
#include "lib/joystick.h"
#include "lib/lcd.h"
#include "lib/tick.h"
#include "lib/uart.h"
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
 * Totals over the current report period printed w/UART once per second.
 * Phases are split at the frame hooks:
 *   logic  previous frame_end -> frame_begin  (input, game ticks)
 *   draw   frame_begin        -> frame_end    (projection, raster, row SPI)
 * Times are in whole ms from time_millis(), per-second totals average out.
 */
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

/* Send a per-frame average as "x.xx" */
static void stat_put_avg(const char *label, uint32_t total) {
    uart_puts(label);
    uart_put_fixed2(total * 100UL / g_stat_frames);
}

/* Print the period totals and start a new period */
static void stat_report(void) {
    uint32_t period = time_millis() - g_stat_period_start;

    uart_puts("fps ");
    uart_put_fixed2((uint32_t)g_stat_frames * 100000UL / period);
    stat_put_avg(" | win/f ", g_stat_windows);
    stat_put_avg(" px/f ", g_stat_pixels);
    stat_put_avg(" | ms/f logic ", g_stat_logic_ms);
    stat_put_avg(" draw ", g_stat_draw_ms);
    stat_put_avg(" total ", g_stat_logic_ms + g_stat_draw_ms);
    uart_puts("\r\n");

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
        g_stat_mark = time_millis(); // keep UART time out of the next logic
    }
}

uint16_t platform_get_ticks(void) { return time_millis(); }

void platform_get_input(PlatformInput *input) {

    input->l_stick_x = joystick_raw_x();
    input->l_stick_y = joystick_raw_y();

    // There is no right stick
    // input->r_stick_x = 0;
    // input->r_stick_y = 0;

    if (button_pressed(BUTTON_B1))
        input->buttons |= BTN_JUMP;
    if (button_pressed(BUTTON_B2))
        input->buttons |= BTN_USE;
}

void platform_play_sound(uint8_t channel, uint8_t sound_id) {}

void platform_puts(const char *s) { uart_puts(s); }
