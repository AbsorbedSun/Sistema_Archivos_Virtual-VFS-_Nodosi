/*
 * cmd_copiar.c - ./vfs copiar rv <disco> <archivo_real> <nombre_virtual>
 *                ./vfs copiar vr <disco> <nombre_virtual> <archivo_real>
 */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include "comandos.h"
#include "bitmap.h"
#include "inodo.h"
#include "directorio.h"
#include "util.h"

/* Verifica, antes de tocar el disco, que el archivo cabe (nodo-i, entrada
 * de directorio y bloques de datos + índices). */
static int validar_espacio(Disco *d, const char *origen, const char *nombre, uint64_t tam)
{
    Entrada e;
    uint32_t datos = bloques_datos_para(tam), indices = bloques_indice_para(datos);

    if (tam > MAX_BYTES)
        return error("'%s' mide %llu bytes (%.2f MB) y excede la capacidad de un nodo-i:\n"
                     "       %u bloques = %llu bytes (~64.26 MB) [10 directos + 256 simple + 65536 doble]",
                     origen, (unsigned long long)tam, tam / 1048576.0,
                     MAX_BLOQUES, (unsigned long long)MAX_BYTES);
    if (dir_buscar(d, nombre, &e) >= 0)
        return error("ya existe un archivo llamado '%s' en el disco virtual", nombre);
    if (d->sb.inodos_libres == 0 || dir_buscar(d, "", &e) < 0)
        return error("no hay nodos-i libres (maximo %u archivos)", N_INODOS);
    if (datos + indices > d->sb.bloques_libres)
        return error("espacio insuficiente en el disco virtual.\n"
                     "       '%s' requiere %u bloques (%u de datos + %u de indices),\n"
                     "       pero solo hay %u libres (%llu bytes). Faltan %u bloques.",
                     origen, datos + indices, datos, indices, d->sb.bloques_libres,
                     (unsigned long long)d->sb.bloques_libres * B,
                     datos + indices - d->sb.bloques_libres);
    return 0;
}

/* Copia el contenido de 'in' al disco; bloque_de() va llenando los
 * directos, el indirecto simple y el doble conforme hacen falta. */
static int escribir_contenido(Disco *d, FILE *in, Inodo *ino, uint64_t tam)
{
    uint8_t buf[B];
    uint32_t datos = bloques_datos_para(tam);
    for (uint32_t i = 0; i < datos; i++) {
        size_t esperado = (i == datos - 1) ? tam - (uint64_t)i * B : B;
        memset(buf, 0, B);
        uint32_t fisico = bloque_de(d, ino, i, 1);
        if (fread(buf, 1, B, in) != esperado || fisico == 0 || escribir_bloque(d, fisico, buf))
            return error("fallo al copiar el bloque %u", i);
    }
    return 0;
}

int cmd_copiar_rv(Disco *d, const char *origen, const char *nombre)
{
    struct stat st;
    if (dir_nombre_invalido(nombre)) return 1;
    if (stat(origen, &st) != 0 || !S_ISREG(st.st_mode))
        return error("'%s' no existe o no es un archivo regular", origen);
    uint64_t tam = (uint64_t)st.st_size;
    if (validar_espacio(d, origen, nombre, tam)) return 1;

    FILE *in = fopen(origen, "rb");
    if (!in) return error("no se pudo abrir '%s'", origen);
    Inodo ino = {0};
    int rc = escribir_contenido(d, in, &ino, tam);
    fclose(in);
    if (rc) {                                        /* revertir lo reservado */
        inodo_liberar(d, &ino);
        return error("la copia se revirtio; el disco virtual no cambio");
    }

    /* Registrar: nodo-i, bitmap de nodos-i y entrada del directorio */
    Entrada e;
    int entrada = dir_buscar(d, "", &e);
    int64_t num = nodo_reservar(d);
    if (entrada < 0 || num < 0) return 1;

    ino.estado         = 1;
    ino.tam_bytes      = (uint32_t)tam;
    ino.bloques_datos  = bloques_datos_para(tam) & 0x7FFFFFFFu;   /* campo de 31 bits */
    ino.fecha_creacion = time(NULL);
    strncpy(e.nombre, nombre, MAX_NOMBRE);
    e.inodo = (uint32_t)num;
    if (inodo_escribir(d, e.inodo, &ino) || dir_escribir(d, (uint32_t)entrada, &e)) return 1;

    printf("Copiado '%s' -> '%s' | nodo-i %u | %llu bytes | %u bloques de datos | "
           "%u de indices | %s\n", origen, nombre, e.inodo, (unsigned long long)tam,
           (unsigned)ino.bloques_datos, bloques_indice_para(ino.bloques_datos),
           nivel_direccionamiento(ino.bloques_datos));
    return 0;
}

int cmd_copiar_vr(Disco *d, const char *nombre, const char *destino)
{
    Entrada e;
    Inodo ino;
    if (dir_nombre_invalido(nombre)) return 1;
    if (dir_buscar(d, nombre, &e) < 0)
        return error("el archivo '%s' no existe en el disco virtual", nombre);
    if (inodo_leer(d, e.inodo, &ino)) return 1;
    if (ino.estado != 1)
        return error("el nodo-i %u de '%s' no esta ocupado (disco inconsistente)", e.inodo, nombre);
    if (ino.bloques_datos != bloques_datos_para(ino.tam_bytes) || ino.bloques_datos > MAX_BLOQUES)
        return error("metadatos inconsistentes en el nodo-i %u (%u bytes, %u bloques)",
                     e.inodo, ino.tam_bytes, (unsigned)ino.bloques_datos);

    FILE *out = fopen(destino, "wb");
    if (!out) return error("no se pudo crear '%s'", destino);

    /* Recorre los bloques en orden lógico y escribe exactamente tam_bytes */
    uint8_t buf[B];
    uint32_t restantes = ino.tam_bytes;
    int rc = 0;
    for (uint32_t i = 0; i < ino.bloques_datos && rc == 0; i++) {
        uint32_t n = restantes < B ? restantes : B;          /* el último va incompleto */
        uint32_t fisico = bloque_de(d, &ino, i, 0);
        if (fisico == 0 || leer_bloque(d, fisico, buf) || fwrite(buf, 1, n, out) != n)
            rc = error("no se pudo extraer el bloque %u de '%s'", i, nombre);
        restantes -= n;
    }
    if (fclose(out) != 0 || rc) {
        remove(destino);
        return 1;
    }
    printf("Copiado '%s' -> '%s' | %u bytes | %u bloques de datos\n",
           nombre, destino, ino.tam_bytes, (unsigned)ino.bloques_datos);
    return 0;
}
