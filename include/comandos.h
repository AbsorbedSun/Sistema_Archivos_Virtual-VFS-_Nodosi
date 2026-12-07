/*
 * comandos.h - Las operaciones de consola del VFS.
 *   formatear crea el disco; las demás reciben un disco ya abierto.
 */
#ifndef COMANDOS_H
#define COMANDOS_H

#include "disco.h"

int cmd_formatear(const char *ruta, const char *tam_mb, int forzar);  /* cmd_formatear.c */
int cmd_copiar_rv(Disco *d, const char *origen_real, const char *nombre);   /* cmd_copiar.c */
int cmd_copiar_vr(Disco *d, const char *nombre, const char *destino_real); /* cmd_copiar.c */
int cmd_borrar(Disco *d, const char *nombre);                         /* cmd_borrar.c    */
int cmd_listar(Disco *d);                                             /* cmd_listar.c    */

#endif
