/*
 * disco.h - Capa más baja: abrir/cerrar el archivo .vfs y leer/escribir
 *           bytes o bloques en una posición exacta (lseek + read/write).
 *           El archivo .vfs nunca se carga completo en memoria.
 */
#ifndef DISCO_H
#define DISCO_H

#include <stdint.h>
#include "estructuras.h"

typedef struct {
    int         fd;          /* descriptor del archivo .vfs                 */
    Superbloque sb;          /* copia en memoria del superbloque            */
    uint32_t    pista;       /* dónde empezar a buscar un bloque libre      */
} Disco;

int disco_crear(Disco *d, const char *ruta, const Superbloque *sb); /* formatear */
int disco_abrir(Disco *d, const char *ruta);
int disco_cerrar(Disco *d, int guardar_superbloque);

int leer(Disco *d, uint64_t offset, void *buf, uint32_t n);
int escribir(Disco *d, uint64_t offset, const void *buf, uint32_t n);

#define leer_bloque(d, num, buf)     leer(d, (uint64_t)(num) * B, buf, B)
#define escribir_bloque(d, num, buf) escribir(d, (uint64_t)(num) * B, buf, B)

#endif
