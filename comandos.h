/*
 * comandos.h - Las cuatro operaciones de consola del VFS.
 */
#ifndef COMANDOS_H
#define COMANDOS_H

int cmd_formatear(const char *ruta_disco, const char *tam_mb_txt, int forzar);
int cmd_copiar_rv(const char *ruta_disco, const char *origen_real, const char *destino_virtual);
int cmd_copiar_vr(const char *ruta_disco, const char *origen_virtual, const char *destino_real);
int cmd_borrar(const char *ruta_disco, const char *nombre_virtual);
int cmd_listar(const char *ruta_disco);

#endif /* COMANDOS_H */
