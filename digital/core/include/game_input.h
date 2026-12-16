#ifndef GAME_INPUT_H
#define GAME_INPUT_H

#include "platform.h"

#define INPUT_CENTER 512
#define INPUT_DEADZONE 50
#define INPUT_MAX 100

typedef struct {
    int16_t move_x;
    int16_t move_y;

    uint16_t held;
    uint16_t pressed;
    uint16_t released;
    /*Buttons States
     Nothing             -  0
     Button 1            -  1
     Joystick Switch     -  2
     Button 2            -  4
     Button 1 + JS       -  3
     Button 1 + Button 2 -  5
     Button 2 + JS       -  6
     All three           -  7*/
} GameInput;

void game_input_init(void);
int16_t game_input_normalize(uint16_t raw);
void game_input_update(const PlatformInput *raw, GameInput *input);

#endif