/*
 * main.c - Lee la línea de comandos, abre el disco y llama al comando.
 */
#include <stdio.h>
#include <string.h>
#include "comandos.h"
#include "util.h"

static int uso(void)
{
    fprintf(stderr,
        "Uso:\n"
        "  ./vfs formatear <archivo_disco> <tamano_MB> [-f]\n"
        "  ./vfs copiar rv <archivo_disco> <archivo_real> <nombre_virtual>\n"
        "  ./vfs copiar vr <archivo_disco> <nombre_virtual> <archivo_real>\n"
        "  ./vfs borrar <archivo_disco> <nombre_virtual>\n"
        "  ./vfs listar <archivo_disco>\n");
    return 1;
}

int main(int argc, char *argv[])
{
    if (argc < 3) return uso();
    const char *cmd = argv[1];

    if (strcmp(cmd, "formatear") == 0) {
        /* La bandera -f puede ir en cualquier posición después de "formatear" */
        const char *arg[2];
        int forzar = 0, n = 0;
        for (int i = 2; i < argc; i++) {
            if (strcmp(argv[i], "-f") == 0) forzar = 1;
            else if (n < 2)                 arg[n++] = argv[i];
            else                            return uso();
        }
        if (n != 2) return uso();
        return cmd_formatear(arg[0], arg[1], forzar);
    }

    /* El resto de los comandos trabaja sobre un disco ya formateado */
    int es_copiar = strcmp(cmd, "copiar") == 0;
    int es_borrar = strcmp(cmd, "borrar") == 0;
    int es_listar = strcmp(cmd, "listar") == 0;
    if ((es_copiar && argc != 6) || (es_borrar && argc != 4) || (es_listar && argc != 3) ||
        !(es_copiar || es_borrar || es_listar))
        return uso();
    if (es_copiar && strcmp(argv[2], "rv") != 0 && strcmp(argv[2], "vr") != 0)
        return error("modo '%s' invalido: use rv (real->virtual) o vr (virtual->real)", argv[2]);

    Disco d;
    if (disco_abrir(&d, es_copiar ? argv[3] : argv[2])) return 1;

    int rc, modifica = 1;
    if (es_listar)                         { rc = cmd_listar(&d); modifica = 0; }
    else if (es_borrar)                    rc = cmd_borrar(&d, argv[3]);
    else if (strcmp(argv[2], "rv") == 0)   rc = cmd_copiar_rv(&d, argv[4], argv[5]);
    else                                   { rc = cmd_copiar_vr(&d, argv[4], argv[5]); modifica = 0; }

    /* Guardar el superbloque solo si el comando cambió los contadores */
    return disco_cerrar(&d, modifica) || rc;
}
