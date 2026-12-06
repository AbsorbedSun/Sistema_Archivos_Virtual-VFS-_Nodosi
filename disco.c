/*
 * disco.c - Acceso de bajo nivel al archivo .vfs.
 * Todas las lecturas/escrituras se hacen posicionando el apuntador con
 * fseeko() sobre el bloque o estructura deseada (nunca se carga el disco
 * completo en memoria).
 */
#include <string.h>
#include <errno.h>
#include "disco.h"
#include "bitmap.h"

void calcular_distribucion(Superbloque *sb, uint32_t total_bloques)
{
    memset(sb, 0, sizeof(*sb));
    memcpy(sb->magia, MAGIA, sizeof(MAGIA));
    sb->tam_bloque    = TAM_BLOQUE;
    sb->total_bloques = total_bloques;
    sb->total_inodos  = TOTAL_INODOS;
    sb->tam_inodo     = TAM_INODO;

    sb->inicio_bitmap_inodos = 1;
    sb->inicio_bitmap_datos  = 2;
    /* Se reserva un bit por cada bloque del disco (cota superior del area
     * de datos); asi el calculo no es circular. */
    sb->bloques_bitmap_datos = (total_bloques + BITS_POR_BLOQUE - 1) / BITS_POR_BLOQUE;

    sb->inicio_tabla_inodos  = sb->inicio_bitmap_datos + sb->bloques_bitmap_datos;
    sb->bloques_tabla_inodos = (TOTAL_INODOS * TAM_INODO + TAM_BLOQUE - 1) / TAM_BLOQUE;

    sb->inicio_directorio    = sb->inicio_tabla_inodos + sb->bloques_tabla_inodos;
    sb->entradas_directorio  = ENTRADAS_DIR;
    sb->bloques_directorio   = (ENTRADAS_DIR * TAM_ENTRADA_DIR + TAM_BLOQUE - 1) / TAM_BLOQUE;

    sb->inicio_datos = sb->inicio_directorio + sb->bloques_directorio;
    sb->total_bloques_datos = (total_bloques > sb->inicio_datos)
                              ? total_bloques - sb->inicio_datos : 0;

    sb->inodos_libres  = TOTAL_INODOS;
    sb->bloques_libres = sb->total_bloques_datos;
}

int disco_leer_bytes(Disco *d, uint64_t offset, void *buf, size_t n)
{
    if (fseeko(d->fp, (off_t)offset, SEEK_SET) != 0) {
        fprintf(stderr, "Error: no se pudo posicionar en el byte %llu (%s)\n",
                (unsigned long long)offset, strerror(errno));
        return -1;
    }
    if (fread(buf, 1, n, d->fp) != n) {
        fprintf(stderr, "Error: lectura incompleta en el byte %llu del disco virtual\n",
                (unsigned long long)offset);
        return -1;
    }
    return 0;
}

int disco_escribir_bytes(Disco *d, uint64_t offset, const void *buf, size_t n)
{
    if (fseeko(d->fp, (off_t)offset, SEEK_SET) != 0) {
        fprintf(stderr, "Error: no se pudo posicionar en el byte %llu (%s)\n",
                (unsigned long long)offset, strerror(errno));
        return -1;
    }
    if (fwrite(buf, 1, n, d->fp) != n) {
        fprintf(stderr, "Error: escritura incompleta en el byte %llu (%s)\n",
                (unsigned long long)offset, strerror(errno));
        return -1;
    }
    return 0;
}

int leer_bloque(Disco *d, uint32_t num, void *buf)
{
    if (num >= d->sb.total_bloques) {
        fprintf(stderr, "Error: bloque %u fuera de rango (N = %u)\n",
                num, d->sb.total_bloques);
        return -1;
    }
    return disco_leer_bytes(d, (uint64_t)num * TAM_BLOQUE, buf, TAM_BLOQUE);
}

int escribir_bloque(Disco *d, uint32_t num, const void *buf)
{
    if (num >= d->sb.total_bloques) {
        fprintf(stderr, "Error: bloque %u fuera de rango (N = %u)\n",
                num, d->sb.total_bloques);
        return -1;
    }
    return disco_escribir_bytes(d, (uint64_t)num * TAM_BLOQUE, buf, TAM_BLOQUE);
}

int guardar_superbloque(Disco *d)
{
    uint8_t bloque[TAM_BLOQUE];
    memset(bloque, 0, sizeof(bloque));
    memcpy(bloque, &d->sb, sizeof(Superbloque));
    return escribir_bloque(d, 0, bloque);
}

int es_bloque_de_datos(const Disco *d, uint32_t num)
{
    return num >= d->sb.inicio_datos && num < d->sb.total_bloques;
}

int disco_abrir(Disco *d, const char *ruta)
{
    memset(d, 0, sizeof(*d));
    d->cache_idx = -1;

    d->fp = fopen(ruta, "r+b");
    if (!d->fp) {
        fprintf(stderr, "Error: no se pudo abrir el disco virtual '%s' (%s)\n",
                ruta, strerror(errno));
        return -1;
    }

    /* Leer el superbloque (bloque 0) */
    uint8_t bloque[TAM_BLOQUE];
    if (fseeko(d->fp, 0, SEEK_SET) != 0 ||
        fread(bloque, 1, TAM_BLOQUE, d->fp) != TAM_BLOQUE) {
        fprintf(stderr, "Error: '%s' es demasiado pequeno para ser un disco virtual\n", ruta);
        fclose(d->fp);
        d->fp = NULL;
        return -1;
    }
    memcpy(&d->sb, bloque, sizeof(Superbloque));

    if (memcmp(d->sb.magia, MAGIA, sizeof(MAGIA)) != 0) {
        fprintf(stderr, "Error: '%s' no es un disco VFS valido (firma magica incorrecta)\n", ruta);
        fclose(d->fp);
        d->fp = NULL;
        return -1;
    }
    if (d->sb.tam_bloque != TAM_BLOQUE || d->sb.total_inodos != TOTAL_INODOS ||
        d->sb.tam_inodo != TAM_INODO) {
        fprintf(stderr, "Error: parametros del superbloque incompatibles "
                        "(B=%u, I=%u, tam_inodo=%u)\n",
                d->sb.tam_bloque, d->sb.total_inodos, d->sb.tam_inodo);
        fclose(d->fp);
        d->fp = NULL;
        return -1;
    }

    /* Verificar que el archivo realmente tenga N bloques */
    if (fseeko(d->fp, 0, SEEK_END) == 0) {
        off_t tam = ftello(d->fp);
        if (tam < (off_t)((uint64_t)d->sb.total_bloques * TAM_BLOQUE)) {
            fprintf(stderr, "Error: el disco esta truncado (%lld bytes, se esperaban %llu)\n",
                    (long long)tam,
                    (unsigned long long)d->sb.total_bloques * TAM_BLOQUE);
            fclose(d->fp);
            d->fp = NULL;
            return -1;
        }
    }
    return 0;
}

int disco_cerrar(Disco *d)
{
    int r = 0;
    if (!d->fp) return 0;
    if (bitmap_vaciar_cache(d) != 0) r = -1;
    if (d->sb_sucio && guardar_superbloque(d) != 0) r = -1;
    if (fclose(d->fp) != 0) r = -1;
    d->fp = NULL;
    return r;
}
