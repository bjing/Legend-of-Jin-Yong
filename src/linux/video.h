#pragma once
#include <stdbool.h>
#include "SDL.h"

// Switch between a window and full screen.
void LinuxToggleFullScreen(SDL_Surface *screen);

// Open the window and return the surface the game draws into, at the game's
// own resolution. The window starts JY_SCALE times larger (default 2) and can
// be resized.
SDL_Surface *LinuxCreateScreen(int width, int height, int bpp);

// Scale the game surface into the window, keeping its proportions, and show it.
void LinuxPresent(SDL_Surface *screen);

// Handle window resizing, redrawing and Alt+Enter (full screen). Returns true
// if the event was used and must not reach the game.
bool LinuxWindowEvent(const SDL_Event *event, SDL_Surface *screen);
