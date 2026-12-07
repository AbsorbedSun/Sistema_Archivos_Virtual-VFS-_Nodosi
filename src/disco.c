/*
 * disco.c - Acceso directo al archivo .vfs mediante lseek/read/write.
 */
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include "disco.h"
#include "util.h"

int leer(Disco *d, uint64_t off, void *buf, uint32_t n)
{
    if (off + n > (uint64_t)d->sb.total_bloques * B)
        return error("lectura fuera del disco (byte %llu)", (unsigned long long)off);
    if (lseek(d->fd, (off_t)off, SEEK_SET) < 0 || read(d->fd, buf, n) != (ssize_t)n)
        return error("no se pudo leer el byte %llu del disco", (unsigned long long)off);
    return 0;
}

int escribir(Disco *d, uint64_t off, const void *buf, uint32_t n)
{
    if (off + n > (uint64_t)d->sb.total_bloques * B)
        return error("escritura fuera del disco (byte %llu)", (unsigned long long)off);
    if (lseek(d->fd, (off_t)off, SEEK_SET) < 0 || write(d->fd, buf, n) != (ssize_t)n)
        return error("no se pudo escribir el byte %llu del disco", (unsigned long long)off);
    return 0;
}

/* Crea el archivo lleno de ceros (bitmaps, tabla de nodos-i y directorio
 * quedan vacíos) y escribe el superbloque en el bloque 0. */
int disco_crear(Disco *d, const char *ruta, const Superbloque *sb)
{
    memset(d, 0, sizeof(*d));
    d->sb = *sb;
    d->fd = open(ruta, O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (d->fd < 0) return error("no se pudo crear '%s'", ruta);

    uint8_t ceros[B] = {0};
    for (uint32_t i = 0; i < sb->total_bloques; i++)
        if (write(d->fd, ceros, B) != B) {
            close(d->fd);
            unlink(ruta);
            return error("no hay espacio en el disco anfitrion para crear '%s'", ruta);
        }
    return disco_cerrar(d, 1);
}

int disco_abrir(Disco *d, const char *ruta)
{
    memset(d, 0, sizeof(*d));
    d->fd = open(ruta, O_RDWR);
    if (d->fd < 0) return error("no se pudo abrir el disco virtual '%s'", ruta);

    off_t tam = lseek(d->fd, 0, SEEK_END);
    if (lseek(d->fd, 0, SEEK_SET) != 0 || read(d->fd, &d->sb, sizeof d->sb) != sizeof d->sb ||
        memcmp(d->sb.magia, MAGIA, sizeof MAGIA) != 0 || d->sb.tam_bloque != B) {
        close(d->fd);
        return error("'%s' no es un disco VFS valido (firma magica incorrecta)", ruta);
    }
    if (tam < (off_t)d->sb.total_bloques * B) {
        close(d->fd);
        return error("el disco '%s' esta truncado", ruta);
    }
    return 0;
}

int disco_cerrar(Disco *d, int guardar)
{
    int rc = guardar ? escribir(d, 0, &d->sb, sizeof d->sb) : 0;
    close(d->fd);
    return rc;
}
