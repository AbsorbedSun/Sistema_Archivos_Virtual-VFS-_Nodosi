/* bitmap.h - Espacio libre: bitmap de nodos-i y bitmap de datos.
 * Reservar/liberar también actualizan los contadores del superbloque. */
#ifndef BITMAP_H
#define BITMAP_H

#include <stdint.h>
#include "disco.h"

int64_t  bitmap_buscar(Disco *d, uint32_t inicio, uint32_t total, uint32_t desde);
int      bitmap_poner(Disco *d, uint32_t inicio, uint32_t bit, int valor); /* valor previo */
uint32_t bitmap_contar(Disco *d, uint32_t inicio, uint32_t total);

int64_t  nodo_reservar(Disco *d);                  /* -1 si no hay libres */
int      nodo_liberar(Disco *d, uint32_t num);

uint32_t bloque_reservar(Disco *d);                /* 0 si no hay libres */
int      bloque_liberar(Disco *d, uint32_t num);
int      bloque_es_de_datos(const Disco *d, uint32_t num);
uint32_t bloques_ocupados(Disco *d);

#endif
