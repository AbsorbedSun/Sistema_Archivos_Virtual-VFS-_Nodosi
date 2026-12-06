/*
 * directorio.h - Directorio raiz plano: tabla fija de entradas
 *                (nombre de hasta 27 caracteres -> numero de nodo-i).
 */
#ifndef DIRECTORIO_H
#define DIRECTORIO_H

#include "disco.h"

int dir_leer_entrada(Disco *d, uint32_t idx, EntradaDir *e);
int dir_escribir_entrada(Disco *d, uint32_t idx, const EntradaDir *e);

/* Devuelve el indice de la entrada con ese nombre, -1 si no existe,
 * -2 si hubo error de E/S. */
int64_t dir_buscar(Disco *d, const char *nombre);
/* Devuelve el indice de una entrada libre, -1 si el directorio esta lleno. */
int64_t dir_buscar_libre(Disco *d);

#endif /* DIRECTORIO_H */
