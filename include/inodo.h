/*
 * inodo.h - Nodos-i y redirección multinivel de bloques:
 *           10 directos + indirecto simple (256) + indirecto doble (256 x 256).
 */
#ifndef INODO_H
#define INODO_H

#include <stdint.h>
#include "disco.h"

int         inodo_leer(Disco *d, uint32_t num, Inodo *ino);
int         inodo_escribir(Disco *d, uint32_t num, const Inodo *ino);

uint32_t    bloques_datos_para(uint64_t bytes);
uint32_t    bloques_indice_para(uint32_t bloques_datos);
const char *nivel_direccionamiento(uint32_t bloques_datos);

/* Traduce el bloque lógico i del archivo al bloque físico del disco.
 * crear = 1: reserva en el camino los bloques de datos e índices que falten.
 * crear = 0: solo consulta.  Devuelve 0 si no existe o hubo error. */
uint32_t    bloque_de(Disco *d, Inodo *ino, uint32_t i, int crear);

/* Libera directos, indirecto simple e indirecto doble (datos e índices).
 * Devuelve cuántos bloques se liberaron. */
uint32_t    inodo_liberar(Disco *d, Inodo *ino);

#endif
