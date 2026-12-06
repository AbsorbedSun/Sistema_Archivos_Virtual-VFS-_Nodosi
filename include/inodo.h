/* inodo.h - Nodos-i: 10 directos + indirecto simple + indirecto doble. */
#ifndef INODO_H
#define INODO_H

#include <stdint.h>
#include "disco.h"

int         inodo_leer(Disco *d, uint32_t num, Inodo *ino);
int         inodo_escribir(Disco *d, uint32_t num, const Inodo *ino);

uint32_t    bloques_datos_para(uint64_t bytes);
uint32_t    bloques_indice_para(uint32_t bloques_datos);
const char *nivel_direccionamiento(uint32_t bloques_datos);

/* Bloque lógico i -> físico. Con crear=1 reserva lo que falte.
 * Devuelve 0 si no existe o hubo error. */
uint32_t    bloque_de(Disco *d, Inodo *ino, uint32_t i, int crear);

/* Devuelve cuántos bloques liberó (datos + índices). */
uint32_t    inodo_liberar(Disco *d, Inodo *ino);

#endif
