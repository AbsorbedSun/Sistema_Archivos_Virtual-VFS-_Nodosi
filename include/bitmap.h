/*
 * bitmap.h - Administración del espacio libre con mapas de bits.
 *   - Bitmap de nodos-i: bit i  => nodo-i i
 *   - Bitmap de datos  : bit j  => bloque (ini_datos + j)
 * Las funciones de reservar/liberar mantienen al día los contadores
 * del superbloque.
 */
#ifndef BITMAP_H
#define BITMAP_H

#include <stdint.h>
#include "disco.h"

/* Operaciones genéricas sobre un bitmap que empieza en el bloque 'inicio' */
int64_t  bitmap_buscar(Disco *d, uint32_t inicio, uint32_t total, uint32_t desde);
int      bitmap_poner(Disco *d, uint32_t inicio, uint32_t bit, int valor); /* devuelve valor previo */
uint32_t bitmap_contar(Disco *d, uint32_t inicio, uint32_t total);

/* Nodos-i */
int64_t  nodo_reservar(Disco *d);                  /* -1 si no hay libres     */
int      nodo_liberar(Disco *d, uint32_t num);

/* Bloques del área de datos */
uint32_t bloque_reservar(Disco *d);                /* 0 si no hay libres      */
int      bloque_liberar(Disco *d, uint32_t num);   /* 1 si se liberó, 0 si no */
int      bloque_es_de_datos(const Disco *d, uint32_t num);
uint32_t bloques_ocupados(Disco *d);               /* cuenta bits en 1        */

#endif
