/*
 * disco.h - Definiciones generales del Sistema de Archivos Virtual (VFS)
 *           basado en nodos-i.
 *
 * Distribucion del archivo .vfs (bloques de 1 KB):
 *
 *   Bloque 0           : Superbloque
 *   Bloque 1           : Bitmap de nodos-i
 *   Bloques 2 .. k     : Bitmap de datos
 *   Bloques k+1 .. m   : Tabla de nodos-i
 *   Bloques m+1 .. r   : Directorio raiz plano
 *   Bloques r+1 .. N-1 : Area de datos (contenido + bloques de indices)
 */
#ifndef DISCO_H
#define DISCO_H

#include <stdio.h>
#include <stdint.h>
#include <sys/types.h>

/* ---------------- Parametros del sistema de archivos ---------------- */
#define TAM_BLOQUE        1024u                     /* B = 1 KB              */
#define PTRS_POR_BLOQUE   (TAM_BLOQUE / sizeof(uint32_t)) /* P = 256         */
#define NUM_DIRECTOS      10u
#define TOTAL_INODOS      128u                      /* I = 128               */
#define TAM_INODO         128u                      /* bytes por nodo-i      */
#define MAX_NOMBRE        27u                       /* + '\0' = 28 bytes     */
#define TAM_ENTRADA_DIR   32u                       /* 28 nombre + 4 nodo-i  */
#define ENTRADAS_DIR      TOTAL_INODOS              /* una entrada por nodo-i*/
#define MAGIA             "VFS_INODE_ESCOM"
#define BLOQUE_NULO       0u   /* el bloque 0 (superbloque) nunca es de datos */

#define BITS_POR_BLOQUE   (TAM_BLOQUE * 8u)         /* 8192                  */

/* Capacidad maxima de un nodo-i: 10 + 256 + 256*256 = 65,802 bloques */
#define MAX_BLOQUES_SIMPLE (NUM_DIRECTOS + PTRS_POR_BLOQUE)            /* 266 */
#define MAX_BLOQUES_ARCHIVO (NUM_DIRECTOS + PTRS_POR_BLOQUE + \
                             PTRS_POR_BLOQUE * PTRS_POR_BLOQUE)        /* 65802 */
#define MAX_BYTES_ARCHIVO  ((uint64_t)MAX_BLOQUES_ARCHIVO * TAM_BLOQUE)

/* Limites del formateo */
#define MIN_TAM_MB 1u
#define MAX_TAM_MB 4096u

/* ---------------- Estructuras en disco ---------------- */

/* Superbloque (bloque 0). Ocupa menos de 1 KB; el resto del bloque son ceros. */
typedef struct {
    char     magia[16];             /* "VFS_INODE_ESCOM"                     */
    uint32_t tam_bloque;            /* B                                     */
    uint32_t total_bloques;         /* N                                     */
    uint32_t total_inodos;          /* I                                     */
    uint32_t inodos_libres;
    uint32_t bloques_libres;        /* bloques libres del area de datos      */

    uint32_t inicio_bitmap_inodos;  /* = 1                                   */
    uint32_t inicio_bitmap_datos;   /* = 2                                   */
    uint32_t bloques_bitmap_datos;
    uint32_t inicio_tabla_inodos;
    uint32_t bloques_tabla_inodos;
    uint32_t inicio_directorio;
    uint32_t bloques_directorio;
    uint32_t entradas_directorio;
    uint32_t inicio_datos;          /* primer bloque del area de datos       */
    uint32_t total_bloques_datos;   /* tamano del area de datos              */
    uint32_t tam_inodo;
    uint32_t reservado;
    int64_t  fecha_formateo;
} Superbloque;

/* Nodo-i. 72 bytes de campos utiles, rellenado a 128 bytes para que
 * los nodos-i nunca crucen la frontera de un bloque (8 nodos-i por bloque). */
typedef struct {
    uint8_t  estado;                     /* 0 = libre, 1 = ocupado            */
    uint8_t  pad[3];
    uint32_t tam_bytes;                  /* tamano exacto del archivo         */
    uint32_t bloques_datos;              /* bloques de datos asignados        */
    uint32_t bloques_indices;            /* bloques de indices asignados      */
    int64_t  fecha_creacion;
    uint32_t directos[NUM_DIRECTOS];     /* 10 apuntadores directos           */
    uint32_t indirecto_simple;           /* bloque con 256 apuntadores        */
    uint32_t indirecto_doble;            /* bloque con 256 -> 256 apuntadores */
    uint8_t  relleno[TAM_INODO - 72];
} Inodo;

/* Entrada del directorio raiz plano (32 bytes). nombre[0]=='\0' => libre. */
typedef struct {
    char     nombre[MAX_NOMBRE + 1];
    uint32_t inodo;
} EntradaDir;

_Static_assert(sizeof(Superbloque) <= TAM_BLOQUE, "Superbloque > 1 bloque");
_Static_assert(sizeof(Inodo) == TAM_INODO, "Inodo debe medir TAM_INODO");
_Static_assert(sizeof(EntradaDir) == TAM_ENTRADA_DIR, "EntradaDir != 32");
_Static_assert(TAM_BLOQUE % TAM_INODO == 0, "Inodos deben alinear al bloque");

/* ---------------- Disco abierto en memoria ----------------
 * Solo se mantiene en RAM el superbloque y UN bloque del bitmap de datos
 * (cache de un solo bloque). Todo lo demas se lee/escribe con fseeko. */
typedef struct {
    FILE       *fp;
    Superbloque sb;
    uint8_t     cache_bitmap[TAM_BLOQUE];
    int64_t     cache_idx;       /* bloque del bitmap cargado (-1 = ninguno) */
    int         cache_sucio;
    uint32_t    pista;           /* bit desde donde buscar el siguiente libre */
    int         sb_sucio;        /* el superbloque cambio y debe guardarse   */
} Disco;

/* ---------------- Funciones de acceso por bloque ---------------- */
int  disco_abrir(Disco *d, const char *ruta);
int  disco_cerrar(Disco *d);               /* vacia caches y guarda sb */
int  disco_leer_bytes(Disco *d, uint64_t offset, void *buf, size_t n);
int  disco_escribir_bytes(Disco *d, uint64_t offset, const void *buf, size_t n);
int  leer_bloque(Disco *d, uint32_t num, void *buf);
int  escribir_bloque(Disco *d, uint32_t num, const void *buf);
int  guardar_superbloque(Disco *d);
int  es_bloque_de_datos(const Disco *d, uint32_t num);

/* Calcula la distribucion de regiones para N bloques */
void calcular_distribucion(Superbloque *sb, uint32_t total_bloques);

#endif /* DISCO_H */
