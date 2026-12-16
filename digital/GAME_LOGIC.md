# PIC24 game logic and integration

The shared C99 rules count coins, advance levels and decide when a run ends.
They use fixed-size state, no dynamic allocation, and no device registers.
The reference course is a small integration fixture. The board bench simulates
contacts with buttons. Neither is the team's final course or display driver.

## File ownership

| Path under digital | Responsibility |
| --- | --- |
| core/include/game_logic.h and core/src/game_logic.c | Portable run state, event priority, effects timing |
| core/include/level_progress.h | Physics step, level interval and speed limits |
| core/include/game_physics.h and core/src/game_physics.c | Read hits and player height, remove coins, set scrolling speed |
| core/include/physics.h and core/src/physics.c | Object kind, gravity, contacts and reference lifetime |
| core/src/main.c | Shared fixed-step loop, restart edge, sound dispatch |
| core/src/demo_course.c and demo_overlay.c | Replaceable test course and counter display |
| core/src/audio.c | Desktop tone synthesis |
| platform/pic24/game_effects.c and .h | Nonblocking UART2 packet sender |
| core/tests/test_game_logic.c and test_game_frame.c | Headless physics and full frame integration checks |
| ../SoundSystem.X | MPLAB X board test with both DFPlayers |

## Try it

With GCC on PATH, run ./test-game.ps1 from this directory in PowerShell.
It runs six programs without SDL or a board. The frame test simulates a wrapping
millisecond clock, pixel output, controls and audio requests.

With SDL3 and CMake installed, build the existing desktop target.

    cmake -S . -B build
    cmake --build build --target gfbaf_sdl

Use left and right arrows to steer. The top-left inset shows the track,
a filled player marker, gold pickups and red hazards. C is coins and L is level.
Stay centered for three pickups. Move right toward the fourth target to test
a barrier, or drive off either edge to test falling. A red X marks a stopped
run. Release and press Space to restart. The inset is the test course view.
The existing 3D renderer still draws the team's sphere.

## Integrate the team course

1. Add core/include to include paths. Compile game_logic.c and game_physics.c
   alongside physics.c, collision.c and fp_math.c. Rebuild all units using
   Object since it gained a trailing kind field. The rules alone only need
   game_logic.c, game_logic.h and level_progress.h.
2. In start_run replace demo_start with world initialization, a supported player
   spawn and course generation. Reject failed spawns. Discard cached references
   across physics_init because it resets generations. Set speed after initialization.
3. In game_tick replace demo_prepare with steering and course generation. Pass
   the current death plane to game_after_physics. Replace demo_overlay with the
   team's HUD. Remove demo_course.c and demo_overlay.c if no longer needed.
4. Spawn zero-initialized objects. Ordinary ground uses TERRAIN. Mark coins
   GHOST and PICKUP. Mark lethal objects BARRIER. GHOST works for trigger-only
   barriers and STATIC enables physical resolution. Read live references before
   rendering. The adapter removes collected coins, so generators must release
   their stale render handles before recycling slots.
5. Preserve this ordering once per 16 ms of active simulation. Never run physics
   again while dead. Continue servicing the UART between frames.

    game_reset(&game);
    physics_set_scroll_speed(game.progress.speed);
    /* Each live tick after input and spawning */
    tick_physics();
    GameCue cue = game_after_physics(&game, player, death_y);
    effects_request(cue);

If the physics interface changes, replace game_after_physics with a call to
game_step(&game, newly_removed_count, barrier_hit, fell). Use one path per tick.
The caller then applies game.progress.speed when running and zero otherwise.
The HUD reads game.coins (uint32_t), game.progress.level and game.phase.
GAME_BARRIER and GAME_FALL preserve the score. GAME_ERROR signals a failed
spawn or missing player. Restart rebuilds the world and resets the score.

### Coordinates and timing

The physics header, jump sign and original physics tests define positive Y as
down. Gravity now adds GRAVITY. The fixture starts at Y = 0 with a death plane
at PX_TO_FP(16). A descending course must update death_y below its lowest
reachable landing. Airborne frames alone never cause death. Z scrolls toward
the player. Object generations skip zero on wrap so reused slots stay valid.
The 8-bit handles are short-lived and should be dropped on despawn.

Level 1 starts at 64 Q10.6 units per tick. Every 1250 ticks add 8, reaching
192 at level 17. Level numbering continues until UINT16_MAX. Coins saturate
at UINT32_MAX. Death takes precedence over scoring and leveling. A simultaneous
level and pickup awards points immediately and plays the jingle first.
Up to eight pending coin cues are retained. Extra pickups still score.
Adjust COIN_TICKS and JINGLE_TICKS in game_logic.c to measured clip lengths.
Defaults are 128 ms and 400 ms. Longer clips may be interrupted.

## Hardware handoff

The standalone SoundSystem.X main owns Timer1, the clock, UARTs, startup
commands and buttons. Do not link both main functions into the team firmware.
For integration use the team's tick source, port the UART startup settings
from SoundSystem.X and compile platform/pic24/game_effects.c. Reserve UART2
for effects. Call effects_service() frequently from the foreground even
while dead. At reset call effects_reset() to discard unsent requests.
It finishes packets already in progress. The driver uses timed spacing,
without module acknowledgement or BUSY feedback.

If keeping the existing shared main, implement platform_play_sound in the
PIC24 platform layer using the following mapping. Link audio.c for sound_play.
Call effects_reset on restart in the PIC24 layer. UART1 remains independent.

    void platform_play_sound(uint8_t channel, uint8_t id) {
        (void)channel;
        switch (id) {
        case SFX_COIN:  effects_request(CUE_COIN); break;
        case SFX_LOSE:  effects_request(CUE_DEATH); break;
        case SFX_LEVEL: effects_request(CUE_LEVEL); break;
        default: break;
        }
    }

The PIC24 platform main is still a placeholder. The shared renderer, board
memory budget, final pin assignments and physical audio timing need hardware
validation. The bench firmware only builds the portable rules and audio path.
