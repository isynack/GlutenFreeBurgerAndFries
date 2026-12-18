/*
 * Interface between game core and hardware.
 *
 * Core calls the PLATFORM functions below to interact with the platform.
 * Implementation in platform/sdl/ for the PC and in platform/pic24 for the PIC24.
 */
#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdbool.h>
#include <stdint.h>

/* Constants */

// Larger screen:
// #define SCREEN_WIDTH 480u
// #define SCREEN_HEIGHT 320u

// Smaller screen:
#define SCREEN_WIDTH 160u
#define SCREEN_HEIGHT 128u

#define AUDIO_SAMPLE_RATE 8000u
#define AUDIO_CHANNELS 3u

#define STICK_MAX 1023u

// Platform is responsible for debouncing
#define BTN_JUMP (1u << 0)
#define BTN_USE (1u << 1)
#define BTN_STRAFE (1u << 2) // unused on-hardware
#define BTN_PAUSE (1u << 3) // B1 on pin 9, P on desktop
#define BTN_QUIT (1u << 15) // PC only for window close

/* Data types */

typedef struct {
    uint16_t buttons;
    uint16_t l_stick_x;
    uint16_t l_stick_y;
    /* does not exist on-hardware */
    uint16_t r_stick_x;
    uint16_t r_stick_y;
} PlatformInput;

/* Functions */

/**
 * Initialize the display, input, tick timer, and audio output.
 */
void init_platform(void);

/**
 * Start a frame! Called by the core before rendering.
 * PIC: Splits the frame stats into logic and draw time.
 * SDL: Can implement slow-mode timing.
 */
void platform_frame_begin(void);

/**
 * Send part of one screen row. Rows arrive top to bottom, at most once per
 * frame. Pixels outside [x0, x1] keep their previous color, the core sends
 * background over anything it wants erased.
 * PIC: One LCD window per call.
 * SDL: Copy into the emulated LCD memory.
 * @param y Row (0 .. SCREEN_HEIGHT - 1)
 * @param x0 First column to send (0 .. SCREEN_WIDTH - 1)
 * @param x1 Last column to send, inclusive (x0 .. SCREEN_WIDTH - 1)
 * @param line Full row of SCREEN_WIDTH RGB565 pixels, only line[x0..x1] is
 * read
 */
void platform_draw_row(uint8_t y, uint8_t x0, uint8_t x1, const uint16_t *line);

/**
 * End a frame.
 * PIC: Waits for the frame to complete.
 * SDL: Update and present render texture.
 */
void platform_frame_end(void);

/**
 * Number of ticks since the platform was initialized
 *
 * Truncate SDL 64-bits ms to emulate PIC's behavior
 *
 * @return Tick count
 */
uint16_t platform_get_ticks(void);

/**
 * Get the current input state
 * SDL: Also handles window events and BTN_QUIT.
 * @param input Pointer to a PlatformInput to fill with the latest debounced
 * input state
 */
void platform_get_input(PlatformInput *input);

/**
 * Start or stop a sound on a channel. The platform blocks its audio interrupt
 * or callback while the channel is updated.
 * @param channel Channel to play on (0 .. AUDIO_CHANNELS - 1)
 * @param sound_id Sound to play, or SOUND_NONE to stop the channel
 */
void platform_play_sound(uint8_t channel, uint8_t sound_id);

/**
 * Stop the background music, or restart it from the first track.
 * Called on death (false) and when the run restarts (true).
 */
void platform_music(bool play);

/**
 * Pause the background music in place, or resume it from where it paused.
 * Called when the pause button toggles the game.
 */
void platform_music_pause(bool paused);

/**
 * Initialize the game core.
 * Called by the platform main() after init_platform().
 */
void init_core(void);

/**
 * Run one game frame. Called once per frame (35 Hz) by the platform main().
 * @return 0 to exit the game (BTN_QUIT), non-zero to keep running
 */
uint8_t core_frame(void);

/**
 * Mix the next audio sample. Runs only in an interrupt context.
 * PIC: Called once per 8 kHz Timer3 interrupt, result written to OC1RS.
 * SDL: Called in a loop from the audio stream callback to fill the buffer.
 * @return Next audio sample
 */
uint8_t core_audio_next_sample(void);

/**
 * Set the state of an audio channel from inside
 * platform_play_sound() while the interrupt or callback is blocked.
 * @param channel Channel to set (0 .. AUDIO_CHANNELS - 1)
 * @param sound_id Sound to play, SOUND_NONE to stop the channel
 */
void core_audio_start(uint8_t channel, uint8_t sound_id);

/*
 * Convert an 8-bit per channel color to RGB565
 *
 * We use rgb565 (5 bits for red, 6 bits for green, and 5 bits for blue) here to
 * get some savings. Green has an extra bit because the human eye is more
 * sensitive to chsades of green.
 *
 * * @param r Red (0-255)
 * @param g Green (0-255)
 * @param b Blue (0-255)
 * @return RGB565 color
 */
static inline uint16_t rgb888_to_rgb_565(uint8_t r, uint8_t g, uint8_t b) {
    return ((uint16_t)(r & 0xF8) << 8 | // top 5 bits of r -> bits 15..1
            (uint16_t)(g & 0xFC) << 3 | // top 6 bits of g -> bits 10..5
            (uint16_t)(b & 0xF8) >> 3); // top 5 bits of b -> bits 4..0
}

/**
 * Send null-terminated string over platform debug interface
 *
 * @param s String to send.
 */
void platform_puts(const char *s);

#endif /* PLATFORM_H */
