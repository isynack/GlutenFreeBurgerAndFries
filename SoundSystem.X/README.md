# SoundSystem.X game logic bench

Open SoundSystem.X in MPLAB X and use Clean and Build after reopening so
the IDE regenerates the makefiles from nbproject/configurations.xml.
The shared source files are linked by relative path. Keep the sibling
digital directory in place. For a direct XC16 build
run ./build-game.ps1 in this folder. Use gamebench.hex for this version.
The older levelbench.hex contains only the earlier level test.

| Control | During play | After death |
| --- | --- | --- |
| RB12 | Collect one coin | Ignored |
| RB13 | Simulate a fatal barrier | Ignored |
| RB14 | Advance a level immediately | Restart at level 1 with zero coins |

Buttons are active low with internal pull-ups. Hold at least 32 ms and release
between presses. Timer1 runs at 16 ms with a 16 MHz instruction clock. Levels
also advance automatically every 20 seconds of active play. Watch game.coins,
game.progress.level, game.progress.speed and game.phase in main in the debugger.

UART1 on RB10 starts music from MP3/0001.mp3 once at startup. UART2 on RB6
plays MP3/0001.mp3 for coins, MP3/0002.mp3 for death and MP3/0003.mp3 for
levels on the second card. Each player has its own speaker. Buttons simulate
events. Falling is exercised by the shared physics tests.

See [the integration guide](../digital/GAME_LOGIC.md)
for the physics interface, screen counters and team firmware integration.
