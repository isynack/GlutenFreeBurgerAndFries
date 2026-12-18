/*
 * File:   lcd.h
 * Author: ijh
 *
 * Created on December 15, 2026
 *
 * ST7735R 128x160 TFT on SPI1. Default is the fastest setup:
 * 8 MHz SCK (FCY / 2), enhanced SPI buffer, 16-bit words.
 * Override the configuration with -D or with a define.
 *
 * Full-frame limits at 8 MHz: 16 bpp ~24.4 fps, 12 bpp ~32.5 fps.
 *
 * Pins (28-pin DIP):
 *   RB5         (pin 14)  LCD D/C, output (0 = command, 1 = data)
 *   RB6         (pin 15)  LCD CS, output, active low
 *   RB7         (pin 16)  LCD RESET, output, active low
 *   RB8 / RP8   (pin 17)  SCK1OUT, output
 *   RB9 / RP9   (pin 18)  SDO1 (LCD SDA / MOSI), output
 *   RB13        (pin 24)  flash CS, removed for now (pin is U1RX)
 *
 * Peripherals: SPI1.
 */

#ifndef LCD_H
#define LCD_H

#include <stdint.h>

/* Configuration */

/* Bits per pixel: 16 (RGB565) or 12 (packed RGB444) */
#ifndef LCD_COLOR_BITS
#define LCD_COLOR_BITS 16
#endif

/* SCK = FCY / (LCD_SPI_PRIMARY * LCD_SPI_SECONDARY)
   Primary: 1, 4, 16 or 64. Secondary: 1 to 8. 1:1 with 1:1 is not allowed.
   If the image shows snow, try secondary 3 (5.3 MHz) or 4 (4 MHz). */
#ifndef LCD_SPI_PRIMARY
#define LCD_SPI_PRIMARY 1
#endif
#ifndef LCD_SPI_SECONDARY
#define LCD_SPI_SECONDARY 2 // 8 MHz, SPI1 maximum
#endif

/* Tab color (also from Adafruit) */
#define LCD_TAB_RED 0
#define LCD_TAB_GREEN 1 // RAM offset of 2 columns, 1 row
#define LCD_TAB_BLACK 2 // RGB color order instead of BGR
#ifndef LCD_TAB
#define LCD_TAB LCD_TAB_BLACK
#endif

/* Rotation as in Adafruit setRotation() with 0, 2 portrait and 1, 3 landscape */
#ifndef LCD_ROTATION
#define LCD_ROTATION 0
#endif

/* Panel geometry */

#if LCD_ROTATION == 1 || LCD_ROTATION == 3
#define LCD_WIDTH 160
#define LCD_HEIGHT 128
#else
#define LCD_WIDTH 128
#define LCD_HEIGHT 160
#endif

/* Words per full-width line for lcd_write_pixels() */
#if LCD_COLOR_BITS == 12
#define LCD_LINE_WORDS (LCD_WIDTH * 3 / 4) // 3 words per 4 pixels
#else
#define LCD_LINE_WORDS LCD_WIDTH // 1 word per pixel
#endif

/* Colors */

/** Pack 8-bit r, g, b into RGB565. */
#define LCD_RGB565(r, g, b)                                                    \
    ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

#define LCD_BLACK 0x0000u
#define LCD_WHITE 0xFFFFu
#define LCD_RED 0xF800u
#define LCD_GREEN 0x07E0u
#define LCD_BLUE 0x001Fu
#define LCD_CYAN 0x07FFu
#define LCD_MAGENTA 0xF81Fu
#define LCD_YELLOW 0xFFE0u

/* Functions */

/**
 * @brief Set up the LCD pins, SPI1, reset the panel, turn on the panel.
 *
 * Blocks for ~1 s. Call after init_clock() and init_time().
 * The screen will be noise until the first draw.
 */
void init_lcd(void);

/**
 * @brief Fill a rectangle with one color.
 *
 * @param x     Left column.
 * @param y     Top row.
 * @param w     Width in pixels, at least 1.
 * @param h     Height in pixels, at least 1.
 * @param color RGB565 color (converted to RGB444 in 12 bpp mode).
 */
void lcd_fill_rect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint16_t color);

/**
 * @brief Draw a digit or '.' with the 5x7 font.
 *
 * Other characters are skipped. Each font dot is drawn as a scale x scale square
 *
 * @param x     Left column.
 * @param y     Top row.
 * @param ch    '0' to '9' or '.'.
 * @param scale Font dot size in pixels, at least 1.
 * @param color RGB565 color.
 */
void lcd_draw_char(uint8_t x, uint8_t y, char ch, uint8_t scale,
                   uint16_t color);

/**
 * @brief Set a window and start sending pixel data.
 *
 * Send data using lcd_write_pixels() and complete transaction using lcd_end_pixels().
 * Pixels go left to right, top to bottom. Do not call other lcd functions before lcd_end_pixels().
 *
 * @param x Left column.
 * @param y Top row.
 * @param w Width in pixels. In 12 bpp mode w * h must be a multiple of 4.
 * @param h Height in pixels.
 */
void lcd_begin_pixels(uint8_t x, uint8_t y, uint8_t w, uint8_t h);

/**
 * @brief Send pixel words between lcd_begin_pixels() and lcd_end_pixels().
 *
 * 16 bpp: one RGB565 word per pixel.
 * 12 bpp: three words per four pixels (see lcd_pack_rgb444()).
 * One full-width line is LCD_LINE_WORDS words.
 *
 * @param words Pixel data.
 * @param n     Number of words.
 */
void lcd_write_pixels(const uint16_t *words, uint16_t n);

/**
 * @brief Wait for the SPI transfer to finish and then deselect the panel.
 */
void lcd_end_pixels(void);

/**
 * @brief Pack RGB565 pixels into 12 bpp words.
 *
 * Every 4 pixels is now 3 words but leftover pixels (n_pixels % 4) are skipped.
 *
 * @param rgb565   Source pixels.
 * @param packed   Destination, n_pixels * 3 / 4 words.
 * @param n_pixels Number of source pixels.
 */
void lcd_pack_rgb444(const uint16_t *rgb565, uint16_t *packed,
                     uint16_t n_pixels);

#endif /* LCD_H */
