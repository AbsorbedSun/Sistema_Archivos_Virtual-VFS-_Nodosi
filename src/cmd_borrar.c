/*
 * cmd_borrar.c - ./vfs borrar <archivo_disco> <nombre_virtual>
 */
#include <stdio.h>
#include "comandos.h"
#include "bitmap.h"
#include "inodo.h"
#include "directorio.h"
#include "util.h"

int cmd_borrar(Disco *d, const char *nombre)
{
    Entrada e;
    Inodo ino;
    if (dir_nombre_invalido(nombre)) return 1;
    int idx = dir_buscar(d, nombre, &e);
    if (idx < 0) return error("el archivo '%s' no existe en el disco virtual", nombre);
    if (inodo_leer(d, e.inodo, &ino)) return 1;

    /* Pasos 1-3: directos, indirecto simple e indirecto doble (datos e índices) */
    uint32_t liberados = inodo_liberar(d, &ino);

    /* Paso 4: nodo-i, su bit en el bitmap y la entrada del directorio */
    Inodo vacio = {0};
    Entrada libre = {0};
    if (inodo_escribir(d, e.inodo, &vacio) || nodo_liberar(d, e.inodo) ||
        dir_escribir(d, (uint32_t)idx, &libre))
        return 1;

    printf("Borrado '%s' | nodo-i %u liberado | %u bloques liberados (%u de datos + %u de indices)\n",
           nombre, e.inodo, liberados, (unsigned)ino.bloques_datos,
           bloques_indice_para(ino.bloques_datos));
    return 0;
}
