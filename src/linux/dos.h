/* Builds the game data from a copy of the original DOS game. */
#ifndef JY_DOS_H
#define JY_DOS_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

// Whether a folder, or one folder below it, holds the DOS game.
bool DosFound(const char *folder);

// source is that folder, a zip of it or an image of its CD (.img, .iso, .cue).
// target is an empty directory and code the program's scripts. Returns NULL, or
// what went wrong.
const char *DosImport(const char *source, const char *target, const char *code);

// Render an XMI song to a 22050 Hz mono WAV file. soundfont is an .sf2 file.
bool XmiToWav(const uint8_t *xmi, size_t size, const char *soundfont, const char *path);

#endif
