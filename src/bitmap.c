/*
 * bitmap.c - Mapas de bits de nodos-i y de bloques de datos.
 *            El bit i de un bitmap vive en el byte i/8, bit i%8.
 */
#include <stdio.h>
#include "bitmap.h"
#include "util.h"

#define BITS_POR_BLOQUE (B * 8)

/* ======================== Operaciones genéricas ======================== */

int64_t bitmap_buscar(Disco *d, uint32_t inicio, uint32_t total, uint32_t desde)
{
    uint8_t buf[B];
    for (uint32_t bit = desde; bit < total; ) {
        uint32_t blq = bit / BITS_POR_BLOQUE;          /* se lee un bloque a la vez */
        if (leer_bloque(d, inicio + blq, buf)) return -1;
        for (; bit < total && bit / BITS_POR_BLOQUE == blq; bit++)
            if (!((buf[(bit % BITS_POR_BLOQUE) / 8] >> (bit % 8)) & 1)) return bit;
    }
    return -1;
}

int bitmap_poner(Disco *d, uint32_t inicio, uint32_t bit, int valor)
{
    uint64_t off = (uint64_t)inicio * B + bit / 8;
    uint8_t byte, mascara = (uint8_t)(1u << (bit % 8));
    if (leer(d, off, &byte, 1)) return -1;
    int antes = (byte & mascara) != 0;
    byte = valor ? (byte | mascara) : (byte & ~mascara);
    return escribir(d, off, &byte, 1) ? -1 : antes;
}

uint32_t bitmap_contar(Disco *d, uint32_t inicio, uint32_t total)
{
    uint8_t buf[B];
    uint32_t cuenta = 0;
    for (uint32_t bit = 0; bit < total; bit++) {
        if (bit % BITS_POR_BLOQUE == 0 && leer_bloque(d, inicio + bit / BITS_POR_BLOQUE, buf))
            return 0;
        cuenta += (buf[(bit % BITS_POR_BLOQUE) / 8] >> (bit % 8)) & 1;
    }
    return cuenta;
}

/* ============================== Nodos-i ============================== */

int64_t nodo_reservar(Disco *d)
{
    int64_t num = bitmap_buscar(d, d->sb.ini_bitmap_inodos, N_INODOS, 0);
    if (num < 0 || bitmap_poner(d, d->sb.ini_bitmap_inodos, (uint32_t)num, 1) < 0) return -1;
    d->sb.inodos_libres--;
    return num;
}

int nodo_liberar(Disco *d, uint32_t num)
{
    if (bitmap_poner(d, d->sb.ini_bitmap_inodos, num, 0) != 1) return 1;
    d->sb.inodos_libres++;
    return 0;
}

/* ========================= Bloques de datos ========================= */

uint32_t bloque_reservar(Disco *d)
{
    Superbloque *sb = &d->sb;
    /* Se busca desde la pista (último liberado/reservado) y, si no hay, desde 0 */
    int64_t bit = bitmap_buscar(d, sb->ini_bitmap_datos, sb->bloques_datos, d->pista);
    if (bit < 0) bit = bitmap_buscar(d, sb->ini_bitmap_datos, sb->bloques_datos, 0);
    if (bit < 0 || bitmap_poner(d, sb->ini_bitmap_datos, (uint32_t)bit, 1) < 0) {
        error("no quedan bloques libres en el area de datos");
        return 0;
    }
    sb->bloques_libres--;
    d->pista = (uint32_t)bit + 1;
    return sb->ini_datos + (uint32_t)bit;
}

int bloque_es_de_datos(const Disco *d, uint32_t num)
{
    return num >= d->sb.ini_datos && num < d->sb.total_bloques;
}

int bloque_liberar(Disco *d, uint32_t num)
{
    Superbloque *sb = &d->sb;
    if (!bloque_es_de_datos(d, num)) {
        fprintf(stderr, "Advertencia: el bloque %u no pertenece al area de datos\n", num);
        return 0;
    }
    uint32_t bit = num - sb->ini_datos;
    if (bitmap_poner(d, sb->ini_bitmap_datos, bit, 0) != 1) {
        fprintf(stderr, "Advertencia: el bloque %u ya estaba libre\n", num);
        return 0;
    }
    sb->bloques_libres++;
    if (bit < d->pista) d->pista = bit;
    return 1;
}

uint32_t bloques_ocupados(Disco *d)
{
    return bitmap_contar(d, d->sb.ini_bitmap_datos, d->sb.bloques_datos);
}
