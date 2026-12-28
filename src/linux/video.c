/* The window surface keeps one size for the whole run. sdl12-compat scales it
 * to whatever size the window has, keeping the proportions. Do not call
 * SDL_SetVideoMode() again after a resize: sdl12-compat 1.2.76 keeps its old,
 * smaller texture and crashes. */
#include <stdlib.h>

#include "video.h"

static SDL_Surface *window;

static int WindowScale(void)
{
    const char *value = getenv("JY_SCALE");
    int scale = value ? atoi(value) : 2;
    return scale >= 1 && scale <= 8 ? scale : 2;
}

SDL_Surface *LinuxCreateScreen(int width, int height, int bpp)
{
    const int scale = WindowScale();
    window = SDL_SetVideoMode(width * scale, height * scale, bpp,
                              SDL_SWSURFACE | SDL_RESIZABLE);
    if (!window) return NULL;
    // SDL_SoftStretch needs both surfaces in the same format.
    const SDL_PixelFormat *format = window->format;
    return SDL_CreateRGBSurface(SDL_SWSURFACE, width, height, format->BitsPerPixel,
                                format->Rmask, format->Gmask, format->Bmask, 0);
}

void LinuxPresent(SDL_Surface *screen)
{
    if (SDL_SoftStretch(screen, NULL, window, NULL) == 0)
        SDL_UpdateRect(window, 0, 0, 0, 0);
}

void LinuxToggleFullScreen(SDL_Surface *screen)
{
    SDL_WM_ToggleFullScreen(window);
    LinuxPresent(screen);
}

bool LinuxWindowEvent(const SDL_Event *event, SDL_Surface *screen)
{
    switch (event->type) {
    case SDL_VIDEORESIZE:
    case SDL_VIDEOEXPOSE:
        break;
    case SDL_KEYDOWN:
        if (event->key.keysym.sym != SDLK_RETURN || !(event->key.keysym.mod & KMOD_ALT))
            return false;
        LinuxToggleFullScreen(screen);
        return true;
    default:
        return false;
    }
    // The game may not draw again for a while, so redraw now.
    LinuxPresent(screen);
    return true;
}
