/*
 * main.c - Punto de entrada del Sistema de Archivos Virtual basado en nodos-i.
 *
 * Uso:
 *   ./vfs formatear [-f] <archivo_disco> <tamano_MB>
 *   ./vfs copiar rv <archivo_disco> <archivo_real> <nombre_virtual>
 *   ./vfs copiar vr <archivo_disco> <nombre_virtual> <archivo_real>
 *   ./vfs borrar <archivo_disco> <nombre_virtual>
 *   ./vfs listar <archivo_disco>
 */
#include <stdio.h>
#include <string.h>
#include "comandos.h"

static void uso(const char *prog)
{
    fprintf(stderr,
        "Sistema de Archivos Virtual basado en nodos-i (bloques de 1 KB)\n\n"
        "Uso:\n"
        "  %s formatear [-f] <archivo_disco> <tamano_MB>\n"
        "  %s copiar rv <archivo_disco> <archivo_real> <nombre_virtual>\n"
        "  %s copiar vr <archivo_disco> <nombre_virtual> <archivo_real>\n"
        "  %s borrar <archivo_disco> <nombre_virtual>\n"
        "  %s listar <archivo_disco>\n\n"
        "Ejemplos:\n"
        "  %s formatear disco.vfs 100\n"
        "  %s copiar rv disco.vfs ./documento.pdf doc_clase.pdf\n"
        "  %s copiar vr disco.vfs doc_clase.pdf ./copia.pdf\n"
        "  %s borrar disco.vfs doc_clase.pdf\n"
        "  %s listar disco.vfs\n",
        prog, prog, prog, prog, prog, prog, prog, prog, prog, prog);
}

int main(int argc, char *argv[])
{
    if (argc < 2) { uso(argv[0]); return 1; }
    const char *cmd = argv[1];

    if (strcmp(cmd, "formatear") == 0) {
        /* Acepta la bandera -f en cualquier posicion despues del comando */
        int forzar = 0;
        const char *pos[2];
        int npos = 0;
        for (int i = 2; i < argc; i++) {
            if (strcmp(argv[i], "-f") == 0) forzar = 1;
            else if (npos < 2) pos[npos++] = argv[i];
            else { npos = 3; break; }
        }
        if (npos != 2) {
            fprintf(stderr, "Uso: %s formatear [-f] <archivo_disco> <tamano_MB>\n", argv[0]);
            return 1;
        }
        return cmd_formatear(pos[0], pos[1], forzar);
    }

    if (strcmp(cmd, "copiar") == 0) {
        if (argc != 6) {
            fprintf(stderr, "Uso: %s copiar [rv|vr] <archivo_disco> <origen> <destino>\n",
                    argv[0]);
            return 1;
        }
        if (strcmp(argv[2], "rv") == 0) return cmd_copiar_rv(argv[3], argv[4], argv[5]);
        if (strcmp(argv[2], "vr") == 0) return cmd_copiar_vr(argv[3], argv[4], argv[5]);
        fprintf(stderr, "Error: modo '%s' invalido; use 'rv' (real->virtual) "
                        "o 'vr' (virtual->real)\n", argv[2]);
        return 1;
    }

    if (strcmp(cmd, "borrar") == 0) {
        if (argc != 4) {
            fprintf(stderr, "Uso: %s borrar <archivo_disco> <nombre_virtual>\n", argv[0]);
            return 1;
        }
        return cmd_borrar(argv[2], argv[3]);
    }

    if (strcmp(cmd, "listar") == 0) {
        if (argc != 3) {
            fprintf(stderr, "Uso: %s listar <archivo_disco>\n", argv[0]);
            return 1;
        }
        return cmd_listar(argv[2]);
    }

    fprintf(stderr, "Error: comando desconocido '%s'\n\n", cmd);
    uso(argv[0]);
    return 1;
}
