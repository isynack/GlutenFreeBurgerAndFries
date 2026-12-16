#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "platform.h"

int main(int argc, char *argv[]) {
    init_platform(); // Window, renderer, audio stream
    init_core();     // Game state
    while (core_frame())
        ; // Tick until quit

    SDL_Quit();
    return 0;
}
