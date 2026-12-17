# Dual DFPlayer bench

Connect PIC pin 25 through 1 kOhm to music RX and music TX to pin 26.
Connect pin 6 through 1 kOhm to effects RX and effects TX to pin 7.
Share ground. Each module uses its own speaker and microSD card.

On the music card, put only consecutive tracks in /MP3 starting at 0001.mp3.
UART1 plays track 1, queries the card count and advances on SD finish messages.
If the count is unavailable the module selects the next file in card order.
Watch music_count, music_track, music_finished and music_error in MPLAB.

Buttons and game timers are disabled. In the debugger set test_effect to
1 (coin), 2 (death) or 3 (level) and resume. The effects card uses the
same numbering in /MP3. Watch effects_finished and effects_error.

Open SoundSystem.X in MPLAB X and use Clean and Build after reopening so
the IDE regenerates the makefiles from nbproject/configurations.xml.
The shared source files are linked by relative path. Keep the sibling
digital directory in place. For a direct XC16 build
run ./build-game.ps1 in this folder. Use gamebench.hex for this version.
The older levelbench.hex contains only the earlier level test.
