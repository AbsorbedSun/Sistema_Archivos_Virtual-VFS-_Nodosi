/*
 * cmd_formatear.c - ./vfs formatear [-f] <archivo_disco> <tamano_MB>
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "comandos.h"
#include "util.h"

#define MIN_MB 1
#define MAX_MB 4096
#define MIN_BLOQUES_DATOS 64u   /* área mínima de datos aceptada */

/* Calcula dónde empieza cada región para un disco de 'mb' megabytes */
static Superbloque calcular_regiones(uint32_t mb)
{
    Superbloque sb = {0};
    memcpy(sb.magia, MAGIA, sizeof MAGIA);
    sb.tam_bloque        = B;
    sb.total_bloques     = mb * 1024;                      /* 1 MB = 1024 bloques */
    sb.total_inodos      = sb.inodos_libres = N_INODOS;
    sb.ini_bitmap_inodos = 1;
    sb.ini_bitmap_datos  = 2;
    sb.ini_tabla_inodos  = 2 + (sb.total_bloques + B * 8 - 1) / (B * 8);
    sb.ini_directorio    = sb.ini_tabla_inodos + N_INODOS * TAM_INODO / B;
    sb.ini_datos         = sb.ini_directorio + N_INODOS * sizeof(Entrada) / B;
    sb.bloques_datos     = sb.bloques_libres = sb.total_bloques - sb.ini_datos;
    return sb;
}

static int confirmar_sobrescritura(const char *ruta)
{
    char resp[8] = "";
    printf("El archivo '%s' ya existe. ¿Desea sobrescribirlo? (s/n): ", ruta);
    fflush(stdout);
    return fgets(resp, sizeof resp, stdin) && (resp[0] == 's' || resp[0] == 'S');
}

static void imprimir_regiones(const Superbloque *sb)
{
    struct { const char *nombre; uint32_t ini, fin; } r[] = {
        { "1. Superbloque",       0,                    0 },
        { "2. Bitmap de nodos-i", 1,                    1 },
        { "3. Bitmap de datos",   2,                    sb->ini_tabla_inodos - 1 },
        { "4. Tabla de nodos-i",  sb->ini_tabla_inodos, sb->ini_directorio - 1 },
        { "5. Directorio raiz",   sb->ini_directorio,   sb->ini_datos - 1 },
        { "6. Area de datos",     sb->ini_datos,        sb->total_bloques - 1 },
    };
    printf("  %-22s %8s %8s %8s\n", "Region", "Inicio", "Fin", "Bloques");
    for (int i = 0; i < 6; i++)
        printf("  %-22s %8u %8u %8u\n", r[i].nombre, r[i].ini, r[i].fin, r[i].fin - r[i].ini + 1);
}

int cmd_formatear(const char *ruta, const char *tam_mb, int forzar)
{
    char *fin;
    long mb = strtol(tam_mb, &fin, 10);
    if (*fin != '\0' || fin == tam_mb || mb < MIN_MB || mb > MAX_MB)
        return error("el tamano debe ser un entero entre %d y %d MB (se recibio '%s')",
                     MIN_MB, MAX_MB, tam_mb);

    Superbloque sb = calcular_regiones((uint32_t)mb);
    if (sb.bloques_datos < MIN_BLOQUES_DATOS)
        return error("%ld MB no alcanzan para las regiones de control (%u bloques) "
                     "y un area minima de datos de %u bloques", mb, sb.ini_datos, MIN_BLOQUES_DATOS);

    if (!forzar && access(ruta, F_OK) == 0 && !confirmar_sobrescritura(ruta)) {
        printf("Operacion cancelada.\n");
        return 1;
    }

    Disco d;
    if (disco_crear(&d, ruta, &sb)) return 1;

    printf("Disco '%s' formateado: %ld MB, %u bloques de %u bytes, %u nodos-i\n\n",
           ruta, mb, sb.total_bloques, B, N_INODOS);
    imprimir_regiones(&sb);
    printf("\n  Archivo maximo por nodo-i: %u bloques = %llu bytes (~64.26 MB)\n",
           MAX_BLOQUES, (unsigned long long)MAX_BYTES);
    return 0;
}
