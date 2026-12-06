/*
 * inodo.c - Lectura/escritura de nodos-i, traducción de bloques lógicos a
 *           físicos y liberación multinivel.
 */
#include "inodo.h"
#include "bitmap.h"
#include "util.h"

static uint64_t offset_inodo(const Disco *d, uint32_t num)
{
    return (uint64_t)d->sb.ini_tabla_inodos * B + (uint64_t)num * TAM_INODO;
}

int inodo_leer(Disco *d, uint32_t num, Inodo *ino)
{
    if (num >= N_INODOS) return error("nodo-i %u fuera de rango (0..%u)", num, N_INODOS - 1);
    return leer(d, offset_inodo(d, num), ino, TAM_INODO);
}

int inodo_escribir(Disco *d, uint32_t num, const Inodo *ino)
{
    if (num >= N_INODOS) return error("nodo-i %u fuera de rango (0..%u)", num, N_INODOS - 1);
    return escribir(d, offset_inodo(d, num), ino, TAM_INODO);
}

/* ============================ Cálculos ============================ */

uint32_t bloques_datos_para(uint64_t bytes)
{
    return (uint32_t)((bytes + B - 1) / B);
}

uint32_t bloques_indice_para(uint32_t n)
{
    if (n <= N_DIRECTOS)     return 0;
    if (n <= N_DIRECTOS + P) return 1;                     /* simple                */
    return 2 + (n - N_DIRECTOS - P + P - 1) / P;           /* simple + doble(1) + doble(2)s */
}

const char *nivel_direccionamiento(uint32_t n)
{
    return n == 0 ? "Vacio" : n <= N_DIRECTOS ? "Directo"
         : n <= N_DIRECTOS + P ? "Ind. simple" : "Ind. doble";
}

/* ===================== Traducción lógico -> físico ===================== */

/* Reserva un bloque; si es de índices lo llena de ceros, así un
 * apuntador en 0 siempre significa "sin asignar". */
static uint32_t nuevo(Disco *d, int es_indice)
{
    uint32_t num = bloque_reservar(d);
    uint32_t ceros[P] = {0};
    if (num && es_indice && escribir_bloque(d, num, ceros)) return 0;
    return num;
}

/* Un apuntador asignado debe caer en el área de datos; si no, el disco
 * está corrupto y se rechaza (así nunca se leen bloques de control). */
static uint32_t validar(Disco *d, uint32_t ptr)
{
    if (ptr != 0 && !bloque_es_de_datos(d, ptr)) {
        error("apuntador corrupto: el bloque %u no pertenece al area de datos", ptr);
        return 0;
    }
    return ptr;
}

/* Apuntador guardado dentro del nodo-i */
static uint32_t en_inodo(Disco *d, uint32_t *ptr, int crear, int es_indice)
{
    if (*ptr == 0 && crear) *ptr = nuevo(d, es_indice);
    return validar(d, *ptr);
}

/* Apuntador k guardado dentro del bloque de índices 'tabla' */
static uint32_t en_tabla(Disco *d, uint32_t tabla, uint32_t k, int crear, int es_indice)
{
    uint32_t ptr = 0;
    uint64_t off = (uint64_t)tabla * B + k * 4;
    if (tabla == 0 || leer(d, off, &ptr, 4)) return 0;
    if (ptr == 0 && crear && (ptr = nuevo(d, es_indice)) != 0)
        if (escribir(d, off, &ptr, 4)) return 0;
    return validar(d, ptr);
}

uint32_t bloque_de(Disco *d, Inodo *ino, uint32_t i, int crear)
{
    if (i < N_DIRECTOS)                                        /* 0 .. 9        */
        return en_inodo(d, &ino->directos[i], crear, 0);
    i -= N_DIRECTOS;
    if (i < P) {                                               /* 10 .. 265     */
        uint32_t t = en_inodo(d, &ino->indirecto_simple, crear, 1);
        return en_tabla(d, t, i, crear, 0);
    }
    i -= P;                                                    /* 266 .. 65801  */
    uint32_t t1 = en_inodo(d, &ino->indirecto_doble, crear, 1);
    uint32_t t2 = en_tabla(d, t1, i / P, crear, 1);
    return en_tabla(d, t2, i % P, crear, 0);
}

/* ============================ Liberación ============================ */

/* nivel 0: bloque de datos
 * nivel 1: bloque de índices -> datos            (indirecto simple)
 * nivel 2: bloque de índices -> índices -> datos (indirecto doble)
 * Primero libera lo que apunta y al final el propio bloque. */
static uint32_t liberar(Disco *d, uint32_t num, int nivel)
{
    if (num == 0) return 0;                            /* apuntador sin asignar */
    if (!bloque_es_de_datos(d, num))
        return bloque_liberar(d, num);                 /* solo emite advertencia */

    uint32_t liberados = 0, tabla[P];
    if (nivel > 0 && leer_bloque(d, num, tabla) == 0)
        for (uint32_t k = 0; k < P; k++) liberados += liberar(d, tabla[k], nivel - 1);
    return liberados + bloque_liberar(d, num);
}

uint32_t inodo_liberar(Disco *d, Inodo *ino)
{
    uint32_t n = 0;
    for (uint32_t k = 0; k < N_DIRECTOS; k++) n += liberar(d, ino->directos[k], 0);
    n += liberar(d, ino->indirecto_simple, 1);
    n += liberar(d, ino->indirecto_doble, 2);
    return n;
}
