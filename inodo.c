/*
 * inodo.c - Lectura/escritura de nodos-i, calculo de bloques de indices,
 *           recorrido y liberacion multinivel.
 */
#include <string.h>
#include "inodo.h"
#include "bitmap.h"

static uint64_t offset_inodo(const Disco *d, uint32_t num)
{
    return (uint64_t)d->sb.inicio_tabla_inodos * TAM_BLOQUE + (uint64_t)num * TAM_INODO;
}

int inodo_leer(Disco *d, uint32_t num, Inodo *ino)
{
    if (num >= d->sb.total_inodos) {
        fprintf(stderr, "Error: nodo-i %u fuera de rango\n", num);
        return -1;
    }
    return disco_leer_bytes(d, offset_inodo(d, num), ino, sizeof(Inodo));
}

int inodo_escribir(Disco *d, uint32_t num, const Inodo *ino)
{
    if (num >= d->sb.total_inodos) {
        fprintf(stderr, "Error: nodo-i %u fuera de rango\n", num);
        return -1;
    }
    return disco_escribir_bytes(d, offset_inodo(d, num), ino, sizeof(Inodo));
}

uint32_t bloques_para_bytes(uint64_t bytes)
{
    return (uint32_t)((bytes + TAM_BLOQUE - 1) / TAM_BLOQUE);
}

uint32_t bloques_indice_necesarios(uint32_t n)
{
    uint32_t idx = 0;
    if (n > NUM_DIRECTOS) idx += 1;                       /* indirecto simple */
    if (n > MAX_BLOQUES_SIMPLE) {
        uint32_t resto = n - MAX_BLOQUES_SIMPLE;
        idx += 1;                                          /* doble, nivel 1   */
        idx += (resto + PTRS_POR_BLOQUE - 1) / PTRS_POR_BLOQUE; /* nivel 2    */
    }
    return idx;
}

/* ---------------------------- Recorrido ---------------------------- */

int inodo_recorrer(Disco *d, const Inodo *ino, VisitarBloque visitar, void *ctx)
{
    uint32_t n = ino->bloques_datos;
    uint32_t i = 0;
    uint32_t tabla[PTRS_POR_BLOQUE];

    /* 1) Apuntadores directos */
    for (; i < n && i < NUM_DIRECTOS; i++) {
        int r = visitar(d, i, ino->directos[i], ctx);
        if (r) return r;
    }
    if (i >= n) return 0;

    /* 2) Indirecto simple */
    if (!es_bloque_de_datos(d, ino->indirecto_simple)) {
        fprintf(stderr, "Error: indirecto simple invalido (%u)\n", ino->indirecto_simple);
        return -1;
    }
    if (leer_bloque(d, ino->indirecto_simple, tabla) != 0) return -1;
    for (uint32_t k = 0; i < n && k < PTRS_POR_BLOQUE; k++, i++) {
        int r = visitar(d, i, tabla[k], ctx);
        if (r) return r;
    }
    if (i >= n) return 0;

    /* 3) Indirecto doble */
    uint32_t nivel1[PTRS_POR_BLOQUE];
    if (!es_bloque_de_datos(d, ino->indirecto_doble)) {
        fprintf(stderr, "Error: indirecto doble invalido (%u)\n", ino->indirecto_doble);
        return -1;
    }
    if (leer_bloque(d, ino->indirecto_doble, nivel1) != 0) return -1;
    for (uint32_t a = 0; i < n && a < PTRS_POR_BLOQUE; a++) {
        if (!es_bloque_de_datos(d, nivel1[a])) {
            fprintf(stderr, "Error: bloque de indices de nivel 2 invalido (%u)\n", nivel1[a]);
            return -1;
        }
        if (leer_bloque(d, nivel1[a], tabla) != 0) return -1;
        for (uint32_t b = 0; i < n && b < PTRS_POR_BLOQUE; b++, i++) {
            int r = visitar(d, i, tabla[b], ctx);
            if (r) return r;
        }
    }
    return 0;
}

/* ---------------------------- Liberacion ---------------------------- */

static void liberar(Disco *d, uint32_t bloque, int64_t *cuenta)
{
    if (bloque == BLOQUE_NULO) return;
    if (bitmap_datos_liberar(d, bloque) == 0) (*cuenta)++;
}

int64_t inodo_liberar_bloques(Disco *d, Inodo *ino)
{
    int64_t cuenta = 0;
    uint32_t n = ino->bloques_datos;
    uint32_t restantes = n;
    uint32_t tabla[PTRS_POR_BLOQUE];

    /* 1) Directos[0..9] */
    for (uint32_t i = 0; i < NUM_DIRECTOS; i++) {
        if (restantes > 0) { liberar(d, ino->directos[i], &cuenta); restantes--; }
        ino->directos[i] = BLOQUE_NULO;
    }

    /* 2) Indirecto simple: sus bloques de datos y el propio bloque de indices */
    if (ino->indirecto_simple != BLOQUE_NULO) {
        if (es_bloque_de_datos(d, ino->indirecto_simple) &&
            leer_bloque(d, ino->indirecto_simple, tabla) == 0) {
            for (uint32_t k = 0; k < PTRS_POR_BLOQUE && restantes > 0; k++, restantes--)
                liberar(d, tabla[k], &cuenta);
        }
        liberar(d, ino->indirecto_simple, &cuenta);
        ino->indirecto_simple = BLOQUE_NULO;
    }

    /* 3) Indirecto doble: cada bloque de nivel 2 (sus datos y el bloque),
     *    y al final el bloque de indices de nivel 1. */
    if (ino->indirecto_doble != BLOQUE_NULO) {
        uint32_t nivel1[PTRS_POR_BLOQUE];
        if (es_bloque_de_datos(d, ino->indirecto_doble) &&
            leer_bloque(d, ino->indirecto_doble, nivel1) == 0) {
            for (uint32_t a = 0; a < PTRS_POR_BLOQUE; a++) {
                if (nivel1[a] == BLOQUE_NULO) continue;
                if (es_bloque_de_datos(d, nivel1[a]) &&
                    leer_bloque(d, nivel1[a], tabla) == 0) {
                    for (uint32_t b = 0; b < PTRS_POR_BLOQUE && restantes > 0; b++, restantes--)
                        liberar(d, tabla[b], &cuenta);
                }
                liberar(d, nivel1[a], &cuenta);
            }
        }
        liberar(d, ino->indirecto_doble, &cuenta);
        ino->indirecto_doble = BLOQUE_NULO;
    }

    ino->bloques_datos = 0;
    ino->bloques_indices = 0;
    return cuenta;
}
