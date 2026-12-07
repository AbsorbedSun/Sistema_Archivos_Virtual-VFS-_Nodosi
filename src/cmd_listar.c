/*
 * cmd_listar.c - ./vfs listar <archivo_disco>
 */
#include <stdio.h>
#include <time.h>
#include "comandos.h"
#include "bitmap.h"
#include "inodo.h"
#include "directorio.h"

#define LINEA "------------------------------------------------------------------" \
              "------------------------------------------"

/* Imprime la tabla de archivos; devuelve los bloques que usan (datos + índices) */
static int imprimir_archivos(Disco *d, uint32_t *usados)
{
    printf("%s\n%-27s %7s %15s %10s %10s %-12s %s\n%s\n", LINEA, "Nombre", "Nodo-i",
           "Tamano (bytes)", "Bloq.datos", "Bloq.indic", "Nivel", "Fecha de creacion", LINEA);

    uint32_t archivos = 0;
    *usados = 0;
    for (uint32_t i = 0; i < N_INODOS; i++) {
        Entrada e;
        Inodo ino;
        if (dir_leer(d, i, &e)) return 1;
        if (e.nombre[0] == '\0') continue;
        if (inodo_leer(d, e.inodo, &ino)) return 1;

        uint32_t datos = ino.bloques_datos, indices = bloques_indice_para(datos);
        char fecha[20];
        time_t t = (time_t)ino.fecha_creacion;
        strftime(fecha, sizeof fecha, "%Y-%m-%d %H:%M:%S", localtime(&t));
        printf("%-27s %7u %15u %10u %10u %-12s %s\n", e.nombre, e.inodo, ino.tam_bytes,
               datos, indices, nivel_direccionamiento(datos), fecha);
        archivos++;
        *usados += datos + indices;
    }
    if (archivos == 0) printf("(el disco virtual no contiene archivos)\n");
    printf("%s\n\n", LINEA);
    return 0;
}

static void imprimir_resumen(Disco *d, uint32_t usados)
{
    Superbloque *sb = &d->sb;
    uint64_t libres = (uint64_t)sb->bloques_libres * B;
    printf("Resumen de ocupacion:\n");
    printf("  Nodos-i libres/totales : %u / %u\n", sb->inodos_libres, sb->total_inodos);
    printf("  Bloques libres/totales : %u / %u (area de datos)\n", sb->bloques_libres, sb->bloques_datos);
    printf("  Espacio disponible     : %llu bytes (%llu KB)\n",
           (unsigned long long)libres, (unsigned long long)libres / 1024);

    /* El bitmap, el superbloque y los nodos-i deben coincidir (sin fugas) */
    uint32_t marcados = bloques_ocupados(d);
    uint32_t segun_sb = sb->bloques_datos - sb->bloques_libres;
    if (marcados == usados && marcados == segun_sb)
        printf("  Consistencia           : OK (bitmap = superbloque = %u bloques ocupados)\n", marcados);
    else
        printf("  Consistencia           : ERROR (bitmap %u, superbloque %u, nodos-i %u)\n",
               marcados, segun_sb, usados);
}

int cmd_listar(Disco *d)
{
    uint32_t usados;
    if (imprimir_archivos(d, &usados)) return 1;
    imprimir_resumen(d, usados);
    return 0;
}
