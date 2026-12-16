/*
 * File:   platform.c
 * Author: ijh
 *
 * Created on December 15, 2026, 6:46 PM
 */

#include "platform.h"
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
static uint8_t g_run_x, g_run_y; // next pixel position in the open run

/* Close the open run, if any */
static void end_run(void) {
    if (g_run_open) {
        lcd_end_pixels();
        g_run_open = false;
    }
}

void init_platform(void) {}

void platform_frame_begin(void) {}

void platform_set_pixel(uint16_t x, uint16_t y, uint8_t r, uint8_t g,
                        uint8_t b) {
    uint16_t color = rgb888_to_rgb_565(r, g, b);

    if (!g_run_open || x != g_run_x || y != g_run_y) {
        end_run();
        lcd_begin_pixels((uint8_t)x, (uint8_t)y, (uint8_t)(LCD_WIDTH - x), 1);
        g_run_open = true;
    }
    lcd_write_pixels(&color, 1);
    g_run_x = (uint8_t)(x + 1);
    g_run_y = (uint8_t)y;
}

void platform_clear_screen() {
    end_run();
    lcd_fill_rect(0, 0, LCD_WIDTH, LCD_HEIGHT, LCD_BLACK);
}

void platform_frame_end(void) { end_run(); }

uint16_t platform_get_ticks(void) { return 0; }

void platform_get_input(PlatformInput *input) {}

void platform_play_sound(uint8_t channel, uint8_t sound_id) {}
