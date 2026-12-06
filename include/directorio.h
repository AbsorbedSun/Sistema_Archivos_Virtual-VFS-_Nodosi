/* directorio.h - Directorio raíz plano: nombre -> nodo-i. */
#ifndef DIRECTORIO_H
#define DIRECTORIO_H

#include <stdint.h>
#include "disco.h"

int dir_leer(Disco *d, uint32_t idx, Entrada *e);
int dir_escribir(Disco *d, uint32_t idx, const Entrada *e);

/* Índice de la entrada o -1. Con "" devuelve la primera libre. */
int dir_buscar(Disco *d, const char *nombre, Entrada *e);

/* 0 si es válido; si no, imprime el error y devuelve 1. */
int dir_nombre_invalido(const char *nombre);

#endif
