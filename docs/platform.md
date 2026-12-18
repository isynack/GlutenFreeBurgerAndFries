# Platform boundary

`digital/core/include/platform.h`. Gameplay never touches hardware directly. The core calls the functions below, and each platform implements them.

| Concern | SDL (`platform/sdl`) | PIC24 (`platform/pic24`) |
|---|---|---|
| Screen | 160×128 RGB565, `platform_draw_row` → emulated LCD memory | `platform_draw_row` → one LCD window per call |
| Input | keyboard/gamepad → `l_stick_x` 0..1023, `BTN_QUIT` on window close | ADC joystick, B1 = pause, B2 = use |
| Time | ms truncated to 16-bit | `time_millis()` |
| Audio | `core_audio_next_sample` mixes 3 square-wave channels | same mixer at 8 kHz Timer3 ISR |
| Cues/music | `platform_play_cue`, `platform_music`, `platform_music_pause` | `platform_play_cue` → `cue_sound` → `platform_play_sound`; music via DFPlayer |

- Per-frame hooks: `platform_frame_begin` / `platform_frame_end` (PIC splits logic vs draw time and reports stats, SDL presents the texture).
- PIC `main.c` also calls `dfplayer_service`, `button_update` and `joystick_update` once per frame before `core_frame`.
- Buttons: `BTN_JUMP`, `BTN_USE` (restart), `BTN_STRAFE` (unused on-hardware), `BTN_PAUSE`, `BTN_QUIT` (PC only).
- Audio (`core/src/audio.c`): 3 channels of square waves, each a `half_period` + `length`. `sound_play` rotates channels round-robin so the oldest sound is cut first. Frequency steps happen mid-sound for the level jingle, the lose sound and the coin.
- Not verified: the audio row in the table above is the least checked part. The `platform.c` files were only skimmed.
