/*
 * directorio.h - Directorio raíz plano: tabla fija de entradas
 *                (nombre de hasta 27 caracteres -> número de nodo-i).
 */
#ifndef DIRECTORIO_H
#define DIRECTORIO_H

#include <stdint.h>
#include "disco.h"

int dir_leer(Disco *d, uint32_t idx, Entrada *e);
int dir_escribir(Disco *d, uint32_t idx, const Entrada *e);

/* Índice de la entrada con ese nombre, o -1 si no existe.
 * Con nombre "" devuelve la primera entrada libre. */
int dir_buscar(Disco *d, const char *nombre, Entrada *e);

/* Valida un nombre virtual: no vacío, máximo 27 caracteres, sin '/'.
 * Devuelve 0 si es válido (si no, imprime el error y devuelve 1). */
int dir_nombre_invalido(const char *nombre);

#endif
