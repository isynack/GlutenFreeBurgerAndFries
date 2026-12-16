#include "game_input.h"
#include <assert.h>
#include <stdio.h>

static void test_joystick(void) {
    // Test maximum movement
    assert(game_input_normalize(0) == -100);
    assert(game_input_normalize(1023) == 100);

    // Test dead zone
    assert(game_input_normalize(462) == 0);
    assert(game_input_normalize(512) == 0);
    assert(game_input_normalize(562) == 0);

    // Test partial movement
    assert(game_input_normalize(256) == -44);
    assert(game_input_normalize(768) == 44);

    // Test invalid input
    assert(game_input_normalize(65535u) == 100);

    printf("Joystick tests passed!\n");
}

static void test_buttons(void) {
    PlatformInput raw = {
        .buttons = 0,
        .stick_x = 512,
        .stick_y = 512
    };

    GameInput input;

    game_input_init();

    // No buttons pressed
    game_input_update(&raw, &input);
    assert(input.held == 0);
    assert(input.pressed == 0);
    assert(input.released == 0);

    // Press a button
    raw.buttons = BTN_FIRE;
    game_input_update(&raw, &input);
    assert(input.held == BTN_FIRE);
    assert(input.pressed == BTN_FIRE);
    assert(input.released == 0);

    // Continue holding the button
    game_input_update(&raw, &input);
    assert(input.held == BTN_FIRE);
    assert(input.pressed == 0);
    assert(input.released == 0);

    // Release the button
    raw.buttons = 0;
    game_input_update(&raw, &input);
    assert(input.held == 0);
    assert(input.pressed == 0);
    assert(input.released == BTN_FIRE);

    printf("Button tests passed!\n");
}

static void test_movement(void) {
    PlatformInput raw = {
        .buttons = 0,
        .stick_x = 0,
        .stick_y = 1023
    };

    GameInput input;

    game_input_init();
    game_input_update(&raw, &input);

    assert(input.move_x == -100);
    assert(input.move_y == 100);

    printf("Movement tests passed!\n");
}

int main(void) {
    test_joystick();
    test_buttons();
    test_movement();

    printf("All game input tests passed!\n");

    return 0;
}