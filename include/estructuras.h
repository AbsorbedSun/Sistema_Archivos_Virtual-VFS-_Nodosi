/* estructuras.h - Constantes y estructuras en disco.
 * Orden en el .vfs: superbloque | bitmap nodos-i | bitmap datos |
 *                   tabla de nodos-i (8 bloques) | directorio (4) | datos */
#ifndef ESTRUCTURAS_H
#define ESTRUCTURAS_H

#include <stdint.h>

#define B           1024u
#define P           (B / 4)                /* apuntadores por bloque */
#define N_DIRECTOS  10u
#define N_INODOS    128u
#define TAM_INODO   64u
#define MAX_NOMBRE  27u
#define MAGIA       "VFS_INODE_ESCOM"
#define MAX_BLOQUES (N_DIRECTOS + P + P * P)        /* 65,802 */
#define MAX_BYTES   ((uint64_t)MAX_BLOQUES * B)     /* ~64.26 MB */

typedef struct {
    char     magia[16];
    uint32_t tam_bloque, total_bloques, total_inodos;
    uint32_t inodos_libres, bloques_libres;
    uint32_t ini_bitmap_inodos, ini_bitmap_datos, ini_tabla_inodos;
    uint32_t ini_directorio, ini_datos, bloques_datos;
} Superbloque;

/* 64 bytes exactos. Los bloques de índices no se guardan, se calculan
 * con bloques_indice_para(). */
typedef struct {
    uint32_t estado        : 1;            /* 0 libre, 1 ocupado */
    uint32_t bloques_datos : 31;
    uint32_t tam_bytes;
    int64_t  fecha_creacion;
    uint32_t directos[N_DIRECTOS];
    uint32_t indirecto_simple;
    uint32_t indirecto_doble;
} Inodo;

typedef struct {                           /* nombre vacío = entrada libre */
    char     nombre[MAX_NOMBRE + 1];
    uint32_t inodo;
} Entrada;

_Static_assert(sizeof(Superbloque) <= B, "El superbloque debe caber en un bloque");
_Static_assert(sizeof(Inodo) == TAM_INODO, "Inodo debe medir 64 bytes");
_Static_assert(sizeof(Entrada) == 32, "Entrada debe medir 32 bytes");

#endif
