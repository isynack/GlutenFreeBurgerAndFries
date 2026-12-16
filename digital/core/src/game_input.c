#include "game_input.h"

static uint16_t s_prev_buttons = 0;

void game_input_init(void) {
    s_prev_buttons = 0;
}

// Convert raw joystick readings into signed movement values.
int16_t game_input_normalize(uint16_t raw) {
    int32_t value;

    if (raw > STICK_MAX)
        raw = STICK_MAX;

    value = (int32_t)raw - INPUT_CENTER;

    // Positive movement
    if (value > INPUT_DEADZONE) {
        return (int16_t)(
            (value - INPUT_DEADZONE) * INPUT_MAX /
            ((int32_t)STICK_MAX - INPUT_CENTER - INPUT_DEADZONE)
        );
    }

    // Negative movement
    if (value < -INPUT_DEADZONE) {
        return (int16_t)(
            (value + INPUT_DEADZONE) * INPUT_MAX /
            (INPUT_CENTER - INPUT_DEADZONE)
        );
    }

    // Joystick is inside the dead zone.
    return 0;
}

// Update joystick movement and button states.
void game_input_update(const PlatformInput *raw, GameInput *input) {
    input->move_x = game_input_normalize(raw->stick_x);
    input->move_y = game_input_normalize(raw->stick_y);

    input->held = raw->buttons;
    input->pressed = (uint16_t)(raw->buttons & ~s_prev_buttons);
    input->released = (uint16_t)(s_prev_buttons & ~raw->buttons);

    s_prev_buttons = raw->buttons;
}