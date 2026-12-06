/*
 * util.c - Utilidades comunes.
 */
#include <stdio.h>
#include <stdarg.h>
#include "util.h"

int error(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "Error: ");
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\n");
    va_end(ap);
    return 1;
}
