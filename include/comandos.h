/* comandos.h - Comandos de consola. Todos menos formatear reciben el disco abierto. */
#ifndef COMANDOS_H
#define COMANDOS_H

#include "disco.h"

int cmd_formatear(const char *ruta, const char *tam_mb, int forzar);
int cmd_copiar_rv(Disco *d, const char *origen_real, const char *nombre);
int cmd_copiar_vr(Disco *d, const char *nombre, const char *destino_real);
int cmd_borrar(Disco *d, const char *nombre);
int cmd_listar(Disco *d);

#endif
