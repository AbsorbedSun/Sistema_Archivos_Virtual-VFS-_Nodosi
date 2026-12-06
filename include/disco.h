/* disco.h - Acceso al archivo .vfs por posición (lseek), sin cargarlo en memoria. */
#ifndef DISCO_H
#define DISCO_H

#include <stdint.h>
#include "estructuras.h"

typedef struct {
    int         fd;
    Superbloque sb;
    uint32_t    pista;       /* desde dónde buscar el siguiente bloque libre */
} Disco;

int disco_crear(Disco *d, const char *ruta, const Superbloque *sb);
int disco_abrir(Disco *d, const char *ruta);
int disco_cerrar(Disco *d, int guardar_superbloque);

int leer(Disco *d, uint64_t offset, void *buf, uint32_t n);
int escribir(Disco *d, uint64_t offset, const void *buf, uint32_t n);

#define leer_bloque(d, num, buf)     leer(d, (uint64_t)(num) * B, buf, B)
#define escribir_bloque(d, num, buf) escribir(d, (uint64_t)(num) * B, buf, B)

#endif
