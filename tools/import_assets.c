/* Runs the first-run DOS import on the build machine, for the 3DS build:
 *     import_assets <jinyong-legend-dos.zip> <empty folder> <code folder>
 * The code folder holds hzmb.dat, setup/dos-recipe.txt and setup/soundfont.sf2.
 * See tools/stage_romfs.py. */
#include <stdarg.h>
#include <stdio.h>

#include "linux/dos.h"

// charset.c reports through this; the engine's version is in jymain.c.
int JY_Error(const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    vfprintf(stderr, format, arguments);
    va_end(arguments);
    fputc('\n', stderr);
    return 0;
}

int main(int argc, char *argv[])
{
    if (argc != 4) {
        fprintf(stderr, "usage: %s <zip> <target> <code>\n", argv[0]);
        return 2;
    }
    const char *error = DosImport(argv[1], argv[2], argv[3]);
    if (error) fprintf(stderr, "%s\n", error);
    return error != NULL;
}
