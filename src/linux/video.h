#pragma once
#include "SDL.h"

// Open the window and return the surface the game draws into, at the game's
// own resolution. The window is JY_SCALE times larger (default 2).
SDL_Surface *LinuxCreateScreen(int width, int height, int bpp);

// Scale the game surface into the window and show it.
void LinuxPresent(SDL_Surface *screen);
