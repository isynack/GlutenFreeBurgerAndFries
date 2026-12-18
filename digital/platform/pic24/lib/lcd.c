/*
 * File:   lcd.c
 * Author: ijh
 *
 * Created on December 15, 2026, 6:58 PM
 */

#include "lcd.h"
#include "pps.h"
#include "tick.h"
#include "xc.h"

/* Configuration checks */

#if LCD_COLOR_BITS != 16 && LCD_COLOR_BITS != 12
#error "LCD_COLOR_BITS must be 16 or 12"
#endif
#if LCD_SPI_PRIMARY != 1 && LCD_SPI_PRIMARY != 4 && LCD_SPI_PRIMARY != 16 &&   \
    LCD_SPI_PRIMARY != 64
#error "LCD_SPI_PRIMARY must be 1, 4, 16 or 64"
#endif
#if LCD_SPI_SECONDARY < 1 || LCD_SPI_SECONDARY > 8
#error "LCD_SPI_SECONDARY must be 1 to 8"
#endif
#if LCD_SPI_PRIMARY == 1 && LCD_SPI_SECONDARY == 1
#error "SPI1 does not allow 1:1 primary with 1:1 secondary"
#endif
#if LCD_ROTATION < 0 || LCD_ROTATION > 3
#error "LCD_ROTATION must be 0 to 3"
#endif

/* Pin configurations */
#define LCD_DC LATBbits.LATB5
#define LCD_DC_TRIS TRISBbits.TRISB5
#define LCD_CS LATBbits.LATB6
#define LCD_CS_TRIS TRISBbits.TRISB6
#define LCD_RST LATBbits.LATB7
#define LCD_RST_TRIS TRISBbits.TRISB7
#define LCD_SCK LATBbits.LATB8
#define LCD_SCK_TRIS TRISBbits.TRISB8
#define LCD_SDO LATBbits.LATB9
#define LCD_SDO_TRIS TRISBbits.TRISB9
// #define FLASH_CS LATBbits.LATB13
// #define FLASH_CS_TRIS TRISBbits.TRISB13
// #define FLASH_CS_PCFG AD1PCFGbits.PCFG11 // RB13 is also AN11

/* SPI1 prescaler register values */
#define SPI_PPRE                                                               \
    (LCD_SPI_PRIMARY == 1    ? 0b11                                            \
     : LCD_SPI_PRIMARY == 4  ? 0b10                                            \
     : LCD_SPI_PRIMARY == 16 ? 0b01                                            \
                             : 0b00)
#define SPI_SPRE (8 - LCD_SPI_SECONDARY) // 0b111 = 1:1 ... 0b000 = 8:1

/* RAM offset for the panel tab, swapped in landscape */
#if LCD_TAB == LCD_TAB_GREEN && (LCD_ROTATION == 1 || LCD_ROTATION == 3)
#define COL_OFF 1
#define ROW_OFF 2
#elif LCD_TAB == LCD_TAB_GREEN
#define COL_OFF 2
#define ROW_OFF 1
#else
#define COL_OFF 0
#define ROW_OFF 0
#endif

/* ST7735 commands */
#define ST_SWRESET 0x01 // software reset
#define ST_SLPOUT 0x11  // sleep out
#define ST_NORON 0x13   // normal display mode
#define ST_INVOFF 0x20  // inversion off
#define ST_DISPON 0x29  // display on
#define ST_CASET 0x2A   // column address set
#define ST_RASET 0x2B   // row address set
#define ST_RAMWR 0x2C   // memory write
#define ST_MADCTL 0x36  // memory access control
#define ST_COLMOD 0x3A  // color mode
#define ST_FRMCTR1 0xB1 // frame rate, normal mode
#define ST_FRMCTR2 0xB2 // frame rate, idle mode
#define ST_FRMCTR3 0xB3 // frame rate, partial mode
#define ST_INVCTR 0xB4  // inversion control
#define ST_PWCTR1 0xC0  // power control 1-5
#define ST_PWCTR2 0xC1
#define ST_PWCTR3 0xC2
#define ST_PWCTR4 0xC3
#define ST_PWCTR5 0xC4
#define ST_VMCTR1 0xC5  // VCOM control
#define ST_GMCTRP1 0xE0 // positive gamma
#define ST_GMCTRN1 0xE1 // negative gamma

/* MADCTL bits */
#define MADCTL_MY 0x80  // row address order
#define MADCTL_MX 0x40  // column address order
#define MADCTL_MV 0x20  // swap rows and columns
#define MADCTL_BGR 0x08 // BGR color order

/* Scan direction for each rotation */
#if LCD_ROTATION == 0
#define MADCTL_ROTATION (MADCTL_MY | MADCTL_MX)
#elif LCD_ROTATION == 1
#define MADCTL_ROTATION (MADCTL_MY | MADCTL_MV)
#elif LCD_ROTATION == 2
#define MADCTL_ROTATION 0
#else
#define MADCTL_ROTATION (MADCTL_MX | MADCTL_MV)
#endif

#if LCD_TAB == LCD_TAB_BLACK
#define MADCTL_VALUE MADCTL_ROTATION
#else
#define MADCTL_VALUE (MADCTL_ROTATION | MADCTL_BGR)
#endif

/* COLMOD values */
#define COLMOD_12 0x03 // RGB444, 3 bytes per 2 pixels
#define COLMOD_16 0x05 // RGB565, 2 bytes per pixel
#if LCD_COLOR_BITS == 12
#define COLMOD_VALUE COLMOD_12
#else
#define COLMOD_VALUE COLMOD_16
#endif

/* Command list: count, {cmd, nargs | LIST_DELAY, args..., [delay ms]} */
#define LIST_DELAY 0x80    // bit 7 of nargs, delay byte follows the args
#define LIST_DELAY_MAX 255 // 255 means 500 ms as per LadyAda
#define LIST_DELAY_MAX_MS 500

/* Reset timing */
#define RESET_HIGH_MS 10
#define RESET_LOW_MS 20   // datasheet needs >= 10 us, but to be safe
#define RESET_WAKE_MS 150 // controller needs ~120 ms to wake

/* convert from RGB565 -> RGB444 keeping the top 4 bits of each channel */
#define RGB444(c)                                                              \
    ((uint16_t)((((c) >> 12) & 0xF) << 8 | (((c) >> 7) & 0xF) << 4 |           \
                (((c) >> 1) & 0xF)))

/* 5x7 font */
#define FONT_W 5
#define FONT_H 7
#define FONT_DOT 10 // index of '.'

/* Initialization procedures (thank you LadyAda) */

// clang-format off
static const uint8_t init_cmds[] = {
    17,
    ST_SWRESET, LIST_DELAY, 150,
    ST_SLPOUT,  LIST_DELAY, LIST_DELAY_MAX,
    ST_FRMCTR1, 3, 0x01, 0x2C, 0x2D,              // rate = fosc / (1 * 2 + 40) * (LINE + 0x2C + 0x2D)
    ST_FRMCTR2, 3, 0x01, 0x2C, 0x2D,
    ST_FRMCTR3, 6, 0x01, 0x2C, 0x2D, 0x01, 0x2C, 0x2D, // dot inversion, then line inversion
    ST_INVCTR,  1, 0x07,                          // no inversion
    ST_PWCTR1,  3, 0xA2, 0x02, 0x84,              // -4.6 V, AUTO mode
    ST_PWCTR2,  1, 0xC5,                          // VGH25 = 2.4 V, VGSEL = -10 V, VGH = 3 * AVDD
    ST_PWCTR3,  2, 0x0A, 0x00,                    // opamp current small, boost frequency
    ST_PWCTR4,  2, 0x8A, 0x2A,                    // BCLK / 2, opamp current small and medium low
    ST_PWCTR5,  2, 0x8A, 0xEE,
    ST_VMCTR1,  1, 0x0E,
    ST_INVOFF,  0,
    ST_MADCTL,  1, MADCTL_VALUE,
    ST_COLMOD,  1, COLMOD_VALUE,
    ST_CASET,   4, 0x00, COL_OFF, 0x00, LCD_WIDTH - 1 + COL_OFF,
    ST_RASET,   4, 0x00, ROW_OFF, 0x00, LCD_HEIGHT - 1 + ROW_OFF,
};

static const uint8_t gamma_on_cmds[] = {
    4,
    ST_GMCTRP1, 16, 0x02, 0x1C, 0x07, 0x12, 0x37, 0x32, 0x29, 0x2D,
                    0x29, 0x25, 0x2B, 0x39, 0x00, 0x01, 0x03, 0x10,
    ST_GMCTRN1, 16, 0x03, 0x1D, 0x07, 0x06, 0x2E, 0x2C, 0x29, 0x2D,
                    0x2E, 0x2E, 0x37, 0x3F, 0x00, 0x00, 0x02, 0x10,
    ST_NORON,   LIST_DELAY, 10,
    ST_DISPON,  LIST_DELAY, 100,
};

/* Font glyphs, column-major, bit 0 = top row */
static const uint8_t font5x7[11][FONT_W] = {
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, // 0
    {0x00, 0x42, 0x7F, 0x40, 0x00}, // 1
    {0x42, 0x61, 0x51, 0x49, 0x46}, // 2
    {0x21, 0x41, 0x45, 0x4B, 0x31}, // 3
    {0x18, 0x14, 0x12, 0x7F, 0x10}, // 4
    {0x27, 0x45, 0x45, 0x45, 0x39}, // 5
    {0x3C, 0x4A, 0x49, 0x49, 0x30}, // 6
    {0x01, 0x71, 0x09, 0x05, 0x03}, // 7
    {0x36, 0x49, 0x49, 0x49, 0x36}, // 8
    {0x06, 0x49, 0x49, 0x29, 0x1E}, // 9
    {0x00, 0x60, 0x60, 0x00, 0x00}, // .
};
// clang-format on

static uint8_t g_pending; // words sent but not yet read back

/* SPI primitives, enhanced buffer */

static void spi_init(void) {
    SPI1STAT = 0; // module off during configuration
    SPI1CON1 = 0;
    SPI1CON1bits.MSTEN = 1; // master mode
    SPI1CON1bits.CKP = 0;   // SCK idles low
    SPI1CON1bits.CKE = 1;   // SPI mode 0 with CKP = 0
    SPI1CON1bits.SSEN = 0;  // SS1 not used, CS driven manually
    SPI1CON1bits.PPRE = SPI_PPRE;
    SPI1CON1bits.SPRE = SPI_SPRE;
    SPI1CON2 = 0;
    SPI1CON2bits.SPIBEN = 1; // enhanced buffer, only changes while SPIEN = 0
    SPI1STATbits.SPIEN = 1;
}

/* Queue a byte or word. Every word sent on SDO also clocks one in on SDI, so
   received words are read and thrown away to prevent SPIROV (overflow) */
static inline void spi_put(uint16_t w) {
    while (SPI1STATbits.SPITBF) // wait for space in the TX FIFO
        ;
    SPI1BUF = w;
    g_pending++;
    while (!SPI1STATbits.SRXMPT) {
        (void)SPI1BUF;
        g_pending--;
    }
}

/* Wait until all queued words are sent */
static void spi_flush(void) {
    while (g_pending) {
        if (!SPI1STATbits.SRXMPT) {
            (void)SPI1BUF; // one word received per finished transfer
            g_pending--;
        }
    }
}

/* Switch between 8-bit (commands) and 16-bit (pixels) transfers,
   MODE16 only changes while SPIEN = 0 */
static void spi_set_mode16(uint8_t on) {
    spi_flush();
    SPI1STATbits.SPIEN = 0;
    SPI1CON1bits.MODE16 = on;
    SPI1STATbits.SPIEN = 1;
}

/* LCD primitives, 8-bit mode */

/* Send a command and its arguments */
static void lcd_command(uint8_t cmd, const uint8_t *args, uint8_t n) {
    LCD_DC = 0; // command mode
    LCD_CS = 0; // select
    spi_put(cmd);
    spi_flush(); // D/C is read on the last bit, wait before changing it
    LCD_DC = 1;  // arguments are data
    while (n--)
        spi_put(*args++);
    spi_flush();
    LCD_CS = 1; // deselect
}

/* Run a LadyAda command list */
static void lcd_run_list(const uint8_t *list) {
    uint8_t n_cmds = *list++; // Number of commands
    while (n_cmds--) {
        uint8_t cmd = *list++; // read opcode, goto next byte
        // argument count byte in array list entry has both flag and count
        // bit 7 = delay, 6-0 = arg count
        // this is why LIST_DELAY = 0x80 = 0b1...0, i.e., bit 7 is set
        // so if this bit is set a delay byte follows this command
        // 0-6 have the number of argument bytes
        uint8_t args = *list++; // read combined flag and count byte

        uint8_t wait = args & LIST_DELAY; // delay flag (keep only bit 7)
        args &= ~LIST_DELAY; // flip all bits of 0x80 -> 0x7F, keep bits 0-6
                             // and clear 7

        lcd_command(cmd, list, args); // send command and its arguments
        list += args;

        if (wait) {
            uint16_t ms = *list++;
            if (ms == LIST_DELAY_MAX)
                ms = LIST_DELAY_MAX_MS; // 255 means 500 as per LadyAda
            delay_ms(ms);
        }
    }
}

static void lcd_reset(void) {
    LCD_RST = 1;
    delay_ms(RESET_HIGH_MS);
    LCD_RST = 0;
    delay_ms(RESET_LOW_MS);
    LCD_RST = 1;
    delay_ms(RESET_WAKE_MS);
}

/* Window last sent to the panel, 0xFF = unknown. The panel keeps its column
   and row range until changed, so an unchanged range is not sent again */
static uint8_t g_win_x0 = 0xFF, g_win_x1 = 0xFF;
static uint8_t g_win_y0 = 0xFF, g_win_y1 = 0xFF;

/* Set the drawing window (including corners), start RAM write */
static void lcd_set_window(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1) {
    // CASET and RASET each take two 16-bit values where the high byte is first
    // If the set window range is already set (stored in memory) we do not need
    // to re-send it.
    if (x0 != g_win_x0 || x1 != g_win_x1) {
        uint8_t cols[4] = {0, (uint8_t)(x0 + COL_OFF), 0,
                           (uint8_t)(x1 + COL_OFF)};
        lcd_command(ST_CASET, cols, sizeof(cols));
        g_win_x0 = x0;
        g_win_x1 = x1;
    }
    if (y0 != g_win_y0 || y1 != g_win_y1) {
        uint8_t rows[4] = {0, (uint8_t)(y0 + ROW_OFF), 0,
                           (uint8_t)(y1 + ROW_OFF)};
        lcd_command(ST_RASET, rows, sizeof(rows));
        g_win_y0 = y0;
        g_win_y1 = y1;
    }
    lcd_command(ST_RAMWR, 0, 0); // RAM pointer back to the window start
}

/* Public API */

void init_lcd(void) {
    // set idle levels before making the pins outputs
    // FLASH_CS_PCFG = 1; // digital
    // FLASH_CS = 1;      // deselect flash
    LCD_CS = 1;        // deselect LCD
    LCD_RST = 0;       // hold in reset until lcd_reset()
    LCD_DC = 0;        // command mode
    LCD_SCK = 0;       // SCK idles low
    LCD_SDO = 0;       // MOSI
    // FLASH_CS_TRIS = 0;
    LCD_CS_TRIS = 0;
    LCD_RST_TRIS = 0;
    LCD_DC_TRIS = 0;
    LCD_SCK_TRIS = 0;
    LCD_SDO_TRIS = 0;

    pps_unlock();
    RPOR4bits.RP8R = PPS_OUT_SCK1OUT; // RP8 is SCK1OUT
    RPOR4bits.RP9R = PPS_OUT_SDO1;    // RP9 is SDO1
    pps_lock();

    spi_init();
    lcd_reset();
    lcd_run_list(init_cmds);
    lcd_run_list(gamma_on_cmds);
}

void lcd_begin_pixels(uint8_t x, uint8_t y, uint8_t w, uint8_t h) {
    lcd_set_window(x, y, (uint8_t)(x + w - 1), (uint8_t)(y + h - 1));
    spi_set_mode16(1); // 16-bit words, no SCK gap between bytes
    LCD_DC = 1;        // pixel data
    LCD_CS = 0;        // select, held for the whole burst
}

void lcd_write_pixels(const uint16_t *words, uint16_t n) {
    while (n--)
        spi_put(*words++);
}

void lcd_end_pixels(void) {
    spi_flush();
    LCD_CS = 1;        // deselect
    spi_set_mode16(0); // 8-bit for commands
}

void lcd_fill_rect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint16_t color) {
    uint16_t n = (uint16_t)w * h;

    lcd_begin_pixels(x, y, w, h);
#if LCD_COLOR_BITS == 12
    {
        // 4 pixels of 12 bits = 48 bits = 3 words
        uint16_t c = RGB444(color);
        uint16_t w0 = (uint16_t)(c << 4 | c >> 8);
        uint16_t w1 = (uint16_t)((c & 0xFF) << 8 | c >> 4);
        uint16_t w2 = (uint16_t)((c & 0xF) << 12 | c);
        uint8_t tail[5] = {(uint8_t)(w0 >> 8), (uint8_t)w0, (uint8_t)(w1 >> 8),
                           (uint8_t)w1, (uint8_t)(w2 >> 8)};
        uint8_t n_tail = (uint8_t)(((n % 4) * 3 + 1) / 2); // bytes, rounded up
        uint8_t i;

        for (n /= 4; n; n--) {
            spi_put(w0);
            spi_put(w1);
            spi_put(w2);
        }
        if (n_tail) { // send the last n % 4 pixels as bytes
            spi_set_mode16(0);
            for (i = 0; i < n_tail; i++)
                spi_put(tail[i]);
        }
    }
#else
    while (n--)
        spi_put(color);
#endif
    lcd_end_pixels();
}

void lcd_draw_char(uint8_t x, uint8_t y, char ch, uint8_t scale,
                   uint16_t color) {
    uint8_t idx, col, row;

    if (ch >= '0' && ch <= '9')
        idx = (uint8_t)(ch - '0');
    else if (ch == '.')
        idx = FONT_DOT;
    else
        return;

    for (col = 0; col < FONT_W; col++) {
        uint8_t bits = font5x7[idx][col];
        for (row = 0; row < FONT_H; row++)
            if (bits & (1u << row))
                lcd_fill_rect((uint8_t)(x + col * scale),
                              (uint8_t)(y + row * scale), scale, scale, color);
    }
}

void lcd_pack_rgb444(const uint16_t *rgb565, uint16_t *packed,
                     uint16_t n_pixels) {
    // pixels a b c d (12 bits each) -> 3 words: aaab bbcc cddd
    for (n_pixels /= 4; n_pixels; n_pixels--) {
        uint16_t a = RGB444(rgb565[0]);
        uint16_t b = RGB444(rgb565[1]);
        uint16_t c = RGB444(rgb565[2]);
        uint16_t d = RGB444(rgb565[3]);
        rgb565 += 4;
        *packed++ = (uint16_t)(a << 4 | b >> 8);
        *packed++ = (uint16_t)((b & 0xFF) << 8 | c >> 4);
        *packed++ = (uint16_t)((c & 0xF) << 12 | d);
    }
}
