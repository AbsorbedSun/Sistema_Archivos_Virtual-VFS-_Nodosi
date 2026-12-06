/*
 * directorio.c - Operaciones sobre el directorio raíz plano.
 */
#include <string.h>
#include "directorio.h"
#include "util.h"

static uint64_t offset_entrada(const Disco *d, uint32_t idx)
{
    return (uint64_t)d->sb.ini_directorio * B + (uint64_t)idx * sizeof(Entrada);
}

int dir_leer(Disco *d, uint32_t idx, Entrada *e)
{
    if (leer(d, offset_entrada(d, idx), e, sizeof *e)) return 1;
    e->nombre[MAX_NOMBRE] = '\0';
    return 0;
}

int dir_escribir(Disco *d, uint32_t idx, const Entrada *e)
{
    return escribir(d, offset_entrada(d, idx), e, sizeof *e);
}

int dir_buscar(Disco *d, const char *nombre, Entrada *e)
{
    for (uint32_t i = 0; i < N_INODOS; i++) {
        if (dir_leer(d, i, e)) return -1;
        if (strcmp(e->nombre, nombre) == 0) return (int)i;
    }
    return -1;
}

int dir_nombre_invalido(const char *nombre)
{
    size_t len = strlen(nombre);
    if (len == 0)            return error("el nombre virtual no puede estar vacio");
    if (len > MAX_NOMBRE)    return error("el nombre '%s' tiene %zu caracteres; el maximo es %u",
                                          nombre, len, MAX_NOMBRE);
    if (strchr(nombre, '/')) return error("el sistema es plano: el nombre no puede contener '/'");
    return 0;
}
