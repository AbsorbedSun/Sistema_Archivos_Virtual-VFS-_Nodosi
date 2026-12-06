/*
 * estructuras.h - Constantes y estructuras tal como se guardan en el disco.
 *
 * Distribución del archivo .vfs (bloques de 1 KB):
 *   Bloque 0          Superbloque
 *   Bloque 1          Bitmap de nodos-i
 *   Bloques 2..k      Bitmap de datos
 *   Bloques k+1..m    Tabla de nodos-i   (128 nodos-i x 64 bytes = 8 bloques)
 *   Bloques m+1..r    Directorio raíz    (128 entradas x 32 bytes = 4 bloques)
 *   Bloques r+1..N-1  Área de datos      (contenido + bloques de índices)
 */
#ifndef ESTRUCTURAS_H
#define ESTRUCTURAS_H

#include <stdint.h>

#define B           1024u                  /* tamaño de bloque                 */
#define P           (B / 4)                /* 256 apuntadores por bloque       */
#define N_DIRECTOS  10u
#define N_INODOS    128u
#define TAM_INODO   64u
#define MAX_NOMBRE  27u
#define MAGIA       "VFS_INODE_ESCOM"
#define MAX_BLOQUES (N_DIRECTOS + P + P * P)        /* 65,802 bloques          */
#define MAX_BYTES   ((uint64_t)MAX_BLOQUES * B)     /* 67,381,248 bytes        */

typedef struct {
    char     magia[16];
    uint32_t tam_bloque, total_bloques, total_inodos;
    uint32_t inodos_libres, bloques_libres;
    uint32_t ini_bitmap_inodos, ini_bitmap_datos, ini_tabla_inodos;
    uint32_t ini_directorio, ini_datos, bloques_datos;
} Superbloque;

/* Nodo-i de exactamente 64 bytes (16 por bloque, la tabla ocupa 8 bloques):
 *   4  estado (1 bit) + bloques_datos (31 bits)  -> comparten un uint32_t
 *   4  tam_bytes
 *   8  fecha_creacion
 *  40  directos[10]
 *   4  indirecto_simple
 *   4  indirecto_doble
 * 31 bits alcanzan para 2,147,483,647 bloques; el máximo real es 65,802.
 * Los bloques de índices no se guardan: se calculan con bloques_indice_para(). */
typedef struct {
    uint32_t estado        : 1;            /* 0 libre, 1 ocupado              */
    uint32_t bloques_datos : 31;           /* bloques de datos asignados      */
    uint32_t tam_bytes;                    /* tamaño exacto en bytes          */
    int64_t  fecha_creacion;
    uint32_t directos[N_DIRECTOS];
    uint32_t indirecto_simple;
    uint32_t indirecto_doble;
} Inodo;

typedef struct {                           /* nombre[0] == '\0' => entrada libre */
    char     nombre[MAX_NOMBRE + 1];
    uint32_t inodo;
} Entrada;

_Static_assert(sizeof(Superbloque) <= B, "El superbloque debe caber en un bloque");
_Static_assert(sizeof(Inodo) == TAM_INODO, "Inodo debe medir 64 bytes");
_Static_assert(sizeof(Entrada) == 32, "Entrada debe medir 32 bytes");

#endif
