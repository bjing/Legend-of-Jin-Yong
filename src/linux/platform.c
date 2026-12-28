/* Linux versions of functions that are 3DS-specific elsewhere in src/. */
#include <stdio.h>

#include "diagnostics.h"

void diagnosticsInit(void)
{
}

void diagnosticsLog(const char *level, const char *message)
{
    fprintf(stderr, "[%s] %s\n", level, message);
}

void diagnosticsCrash(const char *message)
{
    fputs(message, stderr);
}
