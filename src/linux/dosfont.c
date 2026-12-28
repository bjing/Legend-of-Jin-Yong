/* dos.c16 is FONT.C16: 16x16 characters in Big5 order, 157 to a lead byte from
 * 0xA1. dos.e16 is FONT3.E16: 8x16 characters in ASCII order. One bit a pixel,
 * the leftmost in the highest bit. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include "dosfont.h"

typedef struct { uint8_t *data; size_t size; } Glyphs;

static Glyphs chinese, ascii;

static void Read(const char *path, Glyphs *glyphs)
{
    FILE *file = fopen(path, "rb");
    if (!file) return;
    long size = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;
    if (size > 0 && size <= 1024 * 1024 && fseek(file, 0, SEEK_SET) == 0
        && (glyphs->data = malloc((size_t)size)) != NULL) {
        if (fread(glyphs->data, 1, (size_t)size, file) == (size_t)size)
            glyphs->size = (size_t)size;
    }
    fclose(file);
}

// The glyph for the character at *text, advancing past it. NULL if there is none.
static const uint8_t *Next(const uint8_t **text, int *width)
{
    const uint8_t *p = *text;
    if (p[0] < 0x80) {
        *text = p + 1;
        // Dialogue lines keep their carriage return; it takes no room.
        const bool control = p[0] < 0x20;
        *width = control ? 0 : 8;
        const size_t at = control ? 0 : (size_t)p[0] * 16;
        return at + 16 <= ascii.size ? ascii.data + at : NULL;
    }
    const uint8_t lead = p[0], trail = p[1];
    if (lead < 0xa1 || !((trail >= 0x40 && trail <= 0x7e) || (trail >= 0xa1 && trail <= 0xfe)))
        return NULL;
    *text = p + 2;
    *width = 16;
    const int column = trail <= 0x7e ? trail - 0x40 : trail - 0xa1 + 63;
    const size_t at = ((size_t)(lead - 0xa1) * 157 + column) * 32;
    if (at + 32 > chinese.size) return NULL;
    const uint8_t *glyph = chinese.data + at;
    // A blank glyph is a missing character, except for the full-width space.
    if (lead == 0xa1 && trail == 0x40) return glyph;
    for (int i = 0; i < 32; ++i)
        if (glyph[i]) return glyph;
    return NULL;
}

SDL_Surface *DosFontRender(const char *big5, SDL_Color color)
{
    static bool loaded;
    if (!loaded) {
        Read("font/dos.c16", &chinese);
        Read("font/dos.e16", &ascii);
        loaded = true;
    }
    if (!chinese.size || !ascii.size) return NULL;

    const uint8_t *text = (const uint8_t *)big5;
    int width = 0, advance;
    while (*text) {
        if (!Next(&text, &advance)) return NULL;
        width += advance;
    }
    if (!width) return NULL;
    SDL_Surface *surface = SDL_CreateRGBSurface(SDL_SWSURFACE, width, DOS_FONT_SIZE, 32,
                                                0x00ff0000, 0x0000ff00, 0x000000ff, 0xff000000);
    if (!surface) return NULL;
    // New surfaces are transparent; only the set bits become opaque.
    const Uint32 pixel = SDL_MapRGBA(surface->format, color.r, color.g, color.b, 255);
    text = (const uint8_t *)big5;
    for (int left = 0; *text; left += advance) {
        const uint8_t *glyph = Next(&text, &advance);
        for (int y = 0; y < DOS_FONT_SIZE; ++y) {
            const unsigned bits = advance == 16 ? (unsigned)glyph[2 * y] << 8 | glyph[2 * y + 1]
                                                : (unsigned)glyph[y] << 8;
            Uint32 *row = (Uint32 *)((Uint8 *)surface->pixels + y * surface->pitch);
            for (int x = 0; x < advance; ++x)
                if (bits & (0x8000u >> x)) row[left + x] = pixel;
        }
    }
    return surface;
}
