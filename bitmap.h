/*
 * bitmap.h - Administracion del espacio libre mediante mapas de bits.
 *   - Bitmap de nodos-i: bloque 1, bit i => nodo-i i.
 *   - Bitmap de datos  : bloques 2..k, bit j => bloque (inicio_datos + j).
 */
#ifndef BITMAP_H
#define BITMAP_H

#include "disco.h"

/* --- Nodos-i --- */
int bitmap_inodo_buscar_libre(Disco *d, uint32_t *num);    /* no lo marca */
int bitmap_inodo_poner(Disco *d, uint32_t num, int valor); /* 0 o 1       */

/* --- Bloques de datos --- */
int bitmap_datos_reservar(Disco *d, uint32_t *bloque); /* busca, marca, -1 libre */
int bitmap_datos_liberar(Disco *d, uint32_t bloque);   /* desmarca, +1 libre     */
int bitmap_datos_contar_ocupados(Disco *d, uint32_t *ocupados);
int bitmap_vaciar_cache(Disco *d);                     /* escribe bloque sucio   */

#endif /* BITMAP_H */
