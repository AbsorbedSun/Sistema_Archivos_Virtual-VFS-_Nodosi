/*
 * util.h - Utilidades comunes a todos los módulos.
 */
#ifndef UTIL_H
#define UTIL_H

/* Imprime "Error: <mensaje>" en stderr y devuelve 1,
 * para poder escribir:  return error("...");  */
int error(const char *fmt, ...);

#endif
