/*
 * inodo.h - Manejo de nodos-i y de la redireccion multinivel de bloques
 *           (10 directos + indirecto simple + indirecto doble).
 */
#ifndef INODO_H
#define INODO_H

#include "disco.h"

int      inodo_leer(Disco *d, uint32_t num, Inodo *ino);
int      inodo_escribir(Disco *d, uint32_t num, const Inodo *ino);

/* Bloques de datos necesarios para 'bytes' bytes */
uint32_t bloques_para_bytes(uint64_t bytes);
/* Bloques de indices (simple + doble nivel 1 + doble nivel 2) que se
 * necesitan para direccionar 'bloques_datos' bloques de datos. */
uint32_t bloques_indice_necesarios(uint32_t bloques_datos);

/* Libera TODOS los bloques (datos e indices) de un nodo-i, en el orden
 * pedido por la especificacion. Devuelve el numero de bloques liberados. */
int64_t  inodo_liberar_bloques(Disco *d, Inodo *ino);

/* Recorre en orden logico los bloques de datos del nodo-i e invoca
 * 'visitar' con el numero de bloque fisico. Detiene el recorrido si
 * 'visitar' devuelve != 0. */
typedef int (*VisitarBloque)(Disco *d, uint32_t indice_logico,
                             uint32_t bloque_fisico, void *ctx);
int      inodo_recorrer(Disco *d, const Inodo *ino, VisitarBloque visitar, void *ctx);

#endif /* INODO_H */
