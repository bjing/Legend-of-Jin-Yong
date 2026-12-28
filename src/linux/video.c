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
    window = SDL_SetVideoMode(width * scale, height * scale, bpp, SDL_SWSURFACE);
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
