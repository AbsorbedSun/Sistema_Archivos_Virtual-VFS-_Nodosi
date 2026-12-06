/*
 * bitmap.c - Mapas de bits de nodos-i y de bloques de datos.
 *
 * Para el bitmap de datos se mantiene en memoria un unico bloque (cache de
 * 1 KB). Al necesitar otro bloque del bitmap, el actual se escribe en disco
 * (si fue modificado) y se lee el nuevo con fseeko/fread.
 */
#include <string.h>
#include "bitmap.h"

/* ======================= Bitmap de nodos-i ======================= */

int bitmap_inodo_buscar_libre(Disco *d, uint32_t *num)
{
    uint8_t bloque[TAM_BLOQUE];
    if (leer_bloque(d, d->sb.inicio_bitmap_inodos, bloque) != 0) return -1;

    for (uint32_t i = 0; i < d->sb.total_inodos; i++) {
        if (!(bloque[i / 8] & (1u << (i % 8)))) {
            *num = i;
            return 0;
        }
    }
    return -1; /* no hay nodos-i libres */
}

int bitmap_inodo_poner(Disco *d, uint32_t num, int valor)
{
    if (num >= d->sb.total_inodos) return -1;
    uint64_t off = (uint64_t)d->sb.inicio_bitmap_inodos * TAM_BLOQUE + num / 8;
    uint8_t byte;
    if (disco_leer_bytes(d, off, &byte, 1) != 0) return -1;
    if (valor) byte |= (uint8_t)(1u << (num % 8));
    else       byte &= (uint8_t)~(1u << (num % 8));
    return disco_escribir_bytes(d, off, &byte, 1);
}

/* ======================= Bitmap de datos ======================= */

int bitmap_vaciar_cache(Disco *d)
{
    if (d->cache_idx >= 0 && d->cache_sucio) {
        if (escribir_bloque(d, d->sb.inicio_bitmap_datos + (uint32_t)d->cache_idx,
                            d->cache_bitmap) != 0)
            return -1;
        d->cache_sucio = 0;
    }
    return 0;
}

/* Carga en cache el bloque 'idx' (relativo) del bitmap de datos */
static int cargar_bloque_bitmap(Disco *d, uint32_t idx)
{
    if (d->cache_idx == (int64_t)idx) return 0;
    if (bitmap_vaciar_cache(d) != 0) return -1;
    if (leer_bloque(d, d->sb.inicio_bitmap_datos + idx, d->cache_bitmap) != 0) {
        d->cache_idx = -1;
        return -1;
    }
    d->cache_idx = idx;
    d->cache_sucio = 0;
    return 0;
}

int bitmap_datos_reservar(Disco *d, uint32_t *bloque)
{
    uint32_t total = d->sb.total_bloques_datos;
    if (d->sb.bloques_libres == 0 || total == 0) return -1;
    if (d->pista >= total) d->pista = 0;

    /* Busqueda circular a partir de la pista */
    uint32_t bit = d->pista;
    for (uint32_t revisados = 0; revisados < total; ) {
        uint32_t idx = bit / BITS_POR_BLOQUE;
        if (cargar_bloque_bitmap(d, idx) != 0) return -1;

        uint32_t fin_bloque = (idx + 1) * BITS_POR_BLOQUE;
        if (fin_bloque > total) fin_bloque = total;

        while (bit < fin_bloque && revisados < total) {
            uint32_t local = bit % BITS_POR_BLOQUE;
            uint8_t  byte  = d->cache_bitmap[local / 8];
            if (byte == 0xFF && local % 8 == 0 && bit + 8 <= fin_bloque) {
                bit += 8; revisados += 8;          /* byte lleno: saltarlo */
                continue;
            }
            if (!(byte & (1u << (local % 8)))) {
                d->cache_bitmap[local / 8] = (uint8_t)(byte | (1u << (local % 8)));
                d->cache_sucio = 1;
                d->sb.bloques_libres--;
                d->sb_sucio = 1;
                d->pista = bit + 1;
                *bloque = d->sb.inicio_datos + bit;
                return 0;
            }
            bit++; revisados++;
        }
        if (bit >= total) bit = 0;
    }
    return -1;
}

int bitmap_datos_liberar(Disco *d, uint32_t bloque)
{
    if (!es_bloque_de_datos(d, bloque)) {
        fprintf(stderr, "Advertencia: se intento liberar el bloque %u, "
                        "que no pertenece al area de datos\n", bloque);
        return -1;
    }
    uint32_t bit = bloque - d->sb.inicio_datos;
    if (cargar_bloque_bitmap(d, bit / BITS_POR_BLOQUE) != 0) return -1;

    uint32_t local = bit % BITS_POR_BLOQUE;
    uint8_t mascara = (uint8_t)(1u << (local % 8));
    if (!(d->cache_bitmap[local / 8] & mascara)) {
        fprintf(stderr, "Advertencia: el bloque %u ya estaba libre\n", bloque);
        return -1;
    }
    d->cache_bitmap[local / 8] &= (uint8_t)~mascara;
    d->cache_sucio = 1;
    d->sb.bloques_libres++;
    d->sb_sucio = 1;
    if (bit < d->pista) d->pista = bit;
    return 0;
}

int bitmap_datos_contar_ocupados(Disco *d, uint32_t *ocupados)
{
    uint32_t total = d->sb.total_bloques_datos, cuenta = 0;
    for (uint32_t idx = 0; idx * BITS_POR_BLOQUE < total; idx++) {
        if (cargar_bloque_bitmap(d, idx) != 0) return -1;
        uint32_t fin = total - idx * BITS_POR_BLOQUE;
        if (fin > BITS_POR_BLOQUE) fin = BITS_POR_BLOQUE;
        for (uint32_t b = 0; b < fin; b++)
            if (d->cache_bitmap[b / 8] & (1u << (b % 8))) cuenta++;
    }
    *ocupados = cuenta;
    return 0;
}
