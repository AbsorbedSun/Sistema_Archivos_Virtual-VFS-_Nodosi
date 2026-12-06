/*
 * directorio.c - Operaciones sobre el directorio raiz plano.
 */
#include <string.h>
#include "directorio.h"

static uint64_t offset_entrada(const Disco *d, uint32_t idx)
{
    return (uint64_t)d->sb.inicio_directorio * TAM_BLOQUE + (uint64_t)idx * TAM_ENTRADA_DIR;
}

int dir_leer_entrada(Disco *d, uint32_t idx, EntradaDir *e)
{
    if (idx >= d->sb.entradas_directorio) return -1;
    if (disco_leer_bytes(d, offset_entrada(d, idx), e, sizeof(EntradaDir)) != 0) return -1;
    e->nombre[MAX_NOMBRE] = '\0';
    return 0;
}

int dir_escribir_entrada(Disco *d, uint32_t idx, const EntradaDir *e)
{
    if (idx >= d->sb.entradas_directorio) return -1;
    return disco_escribir_bytes(d, offset_entrada(d, idx), e, sizeof(EntradaDir));
}

int64_t dir_buscar(Disco *d, const char *nombre)
{
    EntradaDir e;
    for (uint32_t i = 0; i < d->sb.entradas_directorio; i++) {
        if (dir_leer_entrada(d, i, &e) != 0) return -2;
        if (e.nombre[0] != '\0' && strcmp(e.nombre, nombre) == 0) return i;
    }
    return -1;
}

int64_t dir_buscar_libre(Disco *d)
{
    EntradaDir e;
    for (uint32_t i = 0; i < d->sb.entradas_directorio; i++) {
        if (dir_leer_entrada(d, i, &e) != 0) return -2;
        if (e.nombre[0] == '\0') return i;
    }
    return -1;
}
