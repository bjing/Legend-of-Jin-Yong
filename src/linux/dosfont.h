/* Text in the DOS game's own 16-pixel bitmap font, on Linux and Windows. */
#ifndef JY_DOSFONT_H
#define JY_DOSFONT_H

#include <SDL.h>

#define DOS_FONT_SIZE 16

// A surface holding the Big5 text, or NULL if the font is not installed or
// lacks one of the characters.
SDL_Surface *DosFontRender(const char *big5, SDL_Color color);

#endif
