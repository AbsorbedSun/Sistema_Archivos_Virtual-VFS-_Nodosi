/*
 * comandos.c - Implementacion de formatear, copiar (rv / vr), borrar y listar.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include <ctype.h>
#include <sys/stat.h>
#include <unistd.h>

#include "disco.h"
#include "bitmap.h"
#include "inodo.h"
#include "directorio.h"
#include "comandos.h"

#define MIN_BLOQUES_DATOS 64u   /* area de datos minima aceptada al formatear */

/* ============================== Utilidades ============================== */

static int validar_nombre_virtual(const char *nombre)
{
    size_t len = strlen(nombre);
    if (len == 0) {
        fprintf(stderr, "Error: el nombre del archivo virtual no puede estar vacio\n");
        return -1;
    }
    if (len > MAX_NOMBRE) {
        fprintf(stderr, "Error: el nombre '%s' tiene %zu caracteres; el maximo es %u\n",
                nombre, len, MAX_NOMBRE);
        return -1;
    }
    if (strchr(nombre, '/')) {
        fprintf(stderr, "Error: el sistema es plano (sin subdirectorios); "
                        "el nombre '%s' no puede contener '/'\n", nombre);
        return -1;
    }
    return 0;
}

static void formatear_fecha(int64_t t, char *buf, size_t n)
{
    time_t tt = (time_t)t;
    struct tm *tm = localtime(&tt);
    if (!tm || strftime(buf, n, "%Y-%m-%d %H:%M:%S", tm) == 0)
        snprintf(buf, n, "%lld", (long long)t);
}

static const char *nivel_direccionamiento(uint32_t bloques)
{
    if (bloques == 0)                  return "Vacio";
    if (bloques <= NUM_DIRECTOS)       return "Directo";
    if (bloques <= MAX_BLOQUES_SIMPLE) return "Ind. simple";
    return "Ind. doble";
}

/* ============================== FORMATEAR ============================== */

int cmd_formatear(const char *ruta, const char *tam_mb_txt, int forzar)
{
    /* --- Validar el tamano --- */
    char *fin = NULL;
    errno = 0;
    long long mb = strtoll(tam_mb_txt, &fin, 10);
    if (errno != 0 || fin == tam_mb_txt || *fin != '\0') {
        fprintf(stderr, "Error: '%s' no es un tamano valido en MB (debe ser un entero)\n",
                tam_mb_txt);
        return 1;
    }
    if (mb < (long long)MIN_TAM_MB || mb > (long long)MAX_TAM_MB) {
        fprintf(stderr, "Error: el tamano debe estar entre %u MB y %u MB (se pidio %lld MB)\n",
                MIN_TAM_MB, MAX_TAM_MB, mb);
        return 1;
    }

    uint32_t total_bloques = (uint32_t)(mb * 1024);   /* 1 MB = 1024 bloques de 1 KB */
    Superbloque sb;
    calcular_distribucion(&sb, total_bloques);
    if (sb.total_bloques_datos < MIN_BLOQUES_DATOS) {
        fprintf(stderr, "Error: %lld MB no alcanzan para las regiones de control (%u bloques) "
                        "y un area minima de datos de %u bloques\n",
                mb, sb.inicio_datos, MIN_BLOQUES_DATOS);
        return 1;
    }

    /* --- Confirmar sobrescritura --- */
    struct stat st;
    if (stat(ruta, &st) == 0) {
        if (S_ISDIR(st.st_mode)) {
            fprintf(stderr, "Error: '%s' es un directorio\n", ruta);
            return 1;
        }
        if (!forzar) {
            printf("El archivo '%s' ya existe. ¿Desea sobrescribirlo? (s/n): ", ruta);
            fflush(stdout);
            char resp[16] = {0};
            if (!fgets(resp, sizeof(resp), stdin) ||
                (tolower((unsigned char)resp[0]) != 's' &&
                 tolower((unsigned char)resp[0]) != 'y')) {
                printf("Operacion cancelada. El disco no fue modificado.\n");
                return 1;
            }
        }
    }

    /* --- Crear el archivo y llenarlo de ceros --- */
    FILE *fp = fopen(ruta, "w+b");
    if (!fp) {
        fprintf(stderr, "Error: no se pudo crear '%s' (%s)\n", ruta, strerror(errno));
        return 1;
    }
    uint8_t ceros[TAM_BLOQUE];
    memset(ceros, 0, sizeof(ceros));
    for (uint32_t b = 0; b < total_bloques; b++) {
        if (fwrite(ceros, 1, TAM_BLOQUE, fp) != TAM_BLOQUE) {
            fprintf(stderr, "Error: no se pudo inicializar el bloque %u (%s). "
                            "¿Hay espacio en el disco anfitrion?\n", b, strerror(errno));
            fclose(fp);
            remove(ruta);
            return 1;
        }
    }

    /* --- Escribir las estructuras iniciales --- */
    Disco d;
    memset(&d, 0, sizeof(d));
    d.fp = fp;
    d.cache_idx = -1;
    sb.fecha_formateo = (int64_t)time(NULL);
    d.sb = sb;

    int err = 0;
    err |= guardar_superbloque(&d);                                /* Superbloque  */
    err |= escribir_bloque(&d, sb.inicio_bitmap_inodos, ceros);   /* Bitmap inod. */
    for (uint32_t i = 0; i < sb.bloques_bitmap_datos; i++)        /* Bitmap datos */
        err |= escribir_bloque(&d, sb.inicio_bitmap_datos + i, ceros);
    for (uint32_t i = 0; i < sb.bloques_tabla_inodos; i++)        /* Tabla inodos */
        err |= escribir_bloque(&d, sb.inicio_tabla_inodos + i, ceros);
    for (uint32_t i = 0; i < sb.bloques_directorio; i++)          /* Directorio   */
        err |= escribir_bloque(&d, sb.inicio_directorio + i, ceros);

    if (fclose(fp) != 0) err = 1;
    if (err) {
        fprintf(stderr, "Error: fallo al escribir las estructuras iniciales\n");
        remove(ruta);
        return 1;
    }

    printf("Disco virtual '%s' formateado correctamente (%lld MB).\n\n", ruta, mb);
    printf("  Tamano de bloque (B)  : %u bytes\n", sb.tam_bloque);
    printf("  Total de bloques (N)  : %u\n", sb.total_bloques);
    printf("  Total de nodos-i (I)  : %u (de %u bytes c/u)\n", sb.total_inodos, TAM_INODO);
    printf("\n  %-22s %10s %10s %10s\n", "Region", "Inicio", "Fin", "Bloques");
    printf("  %-22s %10u %10u %10u\n", "1. Superbloque", 0u, 0u, 1u);
    printf("  %-22s %10u %10u %10u\n", "2. Bitmap de nodos-i",
           sb.inicio_bitmap_inodos, sb.inicio_bitmap_inodos, 1u);
    printf("  %-22s %10u %10u %10u\n", "3. Bitmap de datos", sb.inicio_bitmap_datos,
           sb.inicio_bitmap_datos + sb.bloques_bitmap_datos - 1, sb.bloques_bitmap_datos);
    printf("  %-22s %10u %10u %10u\n", "4. Tabla de nodos-i", sb.inicio_tabla_inodos,
           sb.inicio_tabla_inodos + sb.bloques_tabla_inodos - 1, sb.bloques_tabla_inodos);
    printf("  %-22s %10u %10u %10u\n", "5. Directorio raiz", sb.inicio_directorio,
           sb.inicio_directorio + sb.bloques_directorio - 1, sb.bloques_directorio);
    printf("  %-22s %10u %10u %10u\n", "6. Area de datos", sb.inicio_datos,
           sb.total_bloques - 1, sb.total_bloques_datos);
    printf("\n  Espacio de datos libre: %u bloques (%llu bytes)\n",
           sb.bloques_libres, (unsigned long long)sb.bloques_libres * TAM_BLOQUE);
    printf("  Archivo maximo por nodo-i: %u bloques (%llu bytes ~ %.2f MB)\n",
           (unsigned)MAX_BLOQUES_ARCHIVO, (unsigned long long)MAX_BYTES_ARCHIVO,
           MAX_BYTES_ARCHIVO / (1024.0 * 1024.0));
    return 0;
}

/* ============================ COPIAR rv ============================ */

/* Registro de bloques reservados para poder deshacer en caso de error */
typedef struct {
    uint32_t *lista;
    uint32_t  n;
} Reservas;

static int reservar(Disco *d, Reservas *r, uint32_t *bloque)
{
    if (bitmap_datos_reservar(d, bloque) != 0) {
        fprintf(stderr, "Error: no se pudo reservar un bloque de datos libre\n");
        return -1;
    }
    r->lista[r->n++] = *bloque;
    return 0;
}

static void deshacer(Disco *d, Reservas *r)
{
    for (uint32_t i = 0; i < r->n; i++) bitmap_datos_liberar(d, r->lista[i]);
    r->n = 0;
}

int cmd_copiar_rv(const char *ruta_disco, const char *origen, const char *destino)
{
    if (validar_nombre_virtual(destino) != 0) return 1;

    /* --- Validar el archivo real --- */
    struct stat st;
    if (stat(origen, &st) != 0) {
        fprintf(stderr, "Error: no se encontro el archivo real '%s' (%s)\n",
                origen, strerror(errno));
        return 1;
    }
    if (!S_ISREG(st.st_mode)) {
        fprintf(stderr, "Error: '%s' no es un archivo regular\n", origen);
        return 1;
    }
    uint64_t tam = (uint64_t)st.st_size;
    if (tam > MAX_BYTES_ARCHIVO) {
        fprintf(stderr,
            "Error: el archivo '%s' mide %llu bytes (%.2f MB) y excede la capacidad maxima\n"
            "       de un nodo-i: %u bloques = %llu bytes (~%.2f MB)\n"
            "       [10 directos + 256 indirecto simple + 65536 indirecto doble].\n",
            origen, (unsigned long long)tam, tam / (1024.0 * 1024.0),
            (unsigned)MAX_BLOQUES_ARCHIVO, (unsigned long long)MAX_BYTES_ARCHIVO,
            MAX_BYTES_ARCHIVO / (1024.0 * 1024.0));
        return 1;
    }

    Disco d;
    if (disco_abrir(&d, ruta_disco) != 0) return 1;
    int rc = 1;
    FILE *in = NULL;
    Reservas res = { NULL, 0 };

    /* --- Validaciones en el disco virtual --- */
    int64_t existe = dir_buscar(&d, destino);
    if (existe == -2) goto salir;
    if (existe >= 0) {
        fprintf(stderr, "Error: ya existe un archivo llamado '%s' en el disco virtual\n", destino);
        goto salir;
    }
    uint32_t num_inodo;
    if (d.sb.inodos_libres == 0 || bitmap_inodo_buscar_libre(&d, &num_inodo) != 0) {
        fprintf(stderr, "Error: no hay nodos-i libres (maximo %u archivos)\n", d.sb.total_inodos);
        goto salir;
    }
    int64_t entrada = dir_buscar_libre(&d);
    if (entrada < 0) {
        fprintf(stderr, "Error: el directorio raiz esta lleno\n");
        goto salir;
    }

    uint32_t n_datos   = bloques_para_bytes(tam);
    uint32_t n_indices = bloques_indice_necesarios(n_datos);
    uint32_t n_total   = n_datos + n_indices;
    if (n_total > d.sb.bloques_libres) {
        fprintf(stderr,
            "Error: espacio insuficiente en el disco virtual '%s'.\n"
            "       El archivo '%s' (%llu bytes) requiere %u bloques:\n"
            "         - bloques de datos  : %u\n"
            "         - bloques de indices: %u\n"
            "       Bloques libres disponibles: %u (%llu bytes). Faltan %u bloques (%llu KB).\n",
            ruta_disco, origen, (unsigned long long)tam, n_total, n_datos, n_indices,
            d.sb.bloques_libres, (unsigned long long)d.sb.bloques_libres * TAM_BLOQUE,
            n_total - d.sb.bloques_libres,
            (unsigned long long)(n_total - d.sb.bloques_libres));
        goto salir;
    }

    in = fopen(origen, "rb");
    if (!in) {
        fprintf(stderr, "Error: no se pudo abrir '%s' (%s)\n", origen, strerror(errno));
        goto salir;
    }
    res.lista = malloc(sizeof(uint32_t) * (n_total + 1));
    if (!res.lista) {
        fprintf(stderr, "Error: memoria insuficiente\n");
        goto salir;
    }

    /* --- Copia bloque por bloque --- */
    Inodo ino;
    memset(&ino, 0, sizeof(ino));
    uint32_t simple[PTRS_POR_BLOQUE];   /* bloque de indices simple         */
    uint32_t nivel1[PTRS_POR_BLOQUE];   /* bloque de indices doble, nivel 1 */
    uint32_t nivel2[PTRS_POR_BLOQUE];   /* bloque de indices doble, nivel 2 actual */
    uint32_t bloque_nivel2 = BLOQUE_NULO;
    uint8_t  buf[TAM_BLOQUE];

    for (uint32_t i = 0; i < n_datos; i++) {
        size_t leidos = fread(buf, 1, TAM_BLOQUE, in);
        size_t esperado = (i == n_datos - 1) ? (size_t)(tam - (uint64_t)i * TAM_BLOQUE)
                                             : TAM_BLOQUE;
        if (leidos != esperado) {
            fprintf(stderr, "Error: lectura incompleta de '%s' en el bloque %u\n", origen, i);
            goto deshacer_todo;
        }
        if (leidos < TAM_BLOQUE) memset(buf + leidos, 0, TAM_BLOQUE - leidos);

        /* Preparar el apuntador segun el nivel de indireccion */
        uint32_t *ranura;
        if (i < NUM_DIRECTOS) {
            ranura = &ino.directos[i];
        } else if (i < MAX_BLOQUES_SIMPLE) {
            if (i == NUM_DIRECTOS) {               /* activar indirecto simple */
                if (reservar(&d, &res, &ino.indirecto_simple) != 0) goto deshacer_todo;
                memset(simple, 0, sizeof(simple));
                ino.bloques_indices++;
            }
            ranura = &simple[i - NUM_DIRECTOS];
        } else {
            uint32_t j = i - MAX_BLOQUES_SIMPLE;
            uint32_t a = j / PTRS_POR_BLOQUE, b = j % PTRS_POR_BLOQUE;
            if (j == 0) {                          /* activar indirecto doble  */
                if (reservar(&d, &res, &ino.indirecto_doble) != 0) goto deshacer_todo;
                memset(nivel1, 0, sizeof(nivel1));
                ino.bloques_indices++;
            }
            if (b == 0) {                          /* nuevo bloque de nivel 2  */
                if (reservar(&d, &res, &bloque_nivel2) != 0) goto deshacer_todo;
                nivel1[a] = bloque_nivel2;
                memset(nivel2, 0, sizeof(nivel2));
                ino.bloques_indices++;
            }
            ranura = &nivel2[b];
        }

        uint32_t bloque;
        if (reservar(&d, &res, &bloque) != 0) goto deshacer_todo;
        if (escribir_bloque(&d, bloque, buf) != 0) goto deshacer_todo;
        *ranura = bloque;
        ino.bloques_datos++;

        /* Escribir el bloque de nivel 2 cuando se llena o es el ultimo */
        if (i >= MAX_BLOQUES_SIMPLE &&
            ((i - MAX_BLOQUES_SIMPLE) % PTRS_POR_BLOQUE == PTRS_POR_BLOQUE - 1 ||
             i == n_datos - 1)) {
            if (escribir_bloque(&d, bloque_nivel2, nivel2) != 0) goto deshacer_todo;
        }
    }

    /* Bloques de indices simple y doble (nivel 1) */
    if (ino.indirecto_simple != BLOQUE_NULO &&
        escribir_bloque(&d, ino.indirecto_simple, simple) != 0) goto deshacer_todo;
    if (ino.indirecto_doble != BLOQUE_NULO &&
        escribir_bloque(&d, ino.indirecto_doble, nivel1) != 0) goto deshacer_todo;

    /* --- Confirmar: nodo-i, bitmap de nodos-i, directorio y superbloque --- */
    ino.estado = 1;
    ino.tam_bytes = (uint32_t)tam;
    ino.fecha_creacion = (int64_t)time(NULL);
    if (inodo_escribir(&d, num_inodo, &ino) != 0) goto deshacer_todo;
    if (bitmap_inodo_poner(&d, num_inodo, 1) != 0) goto deshacer_todo;

    EntradaDir e;
    memset(&e, 0, sizeof(e));
    strncpy(e.nombre, destino, MAX_NOMBRE);
    e.inodo = num_inodo;
    if (dir_escribir_entrada(&d, (uint32_t)entrada, &e) != 0) {
        bitmap_inodo_poner(&d, num_inodo, 0);
        goto deshacer_todo;
    }
    d.sb.inodos_libres--;
    d.sb_sucio = 1;

    printf("Copiado '%s' -> '%s' (real -> virtual)\n", origen, destino);
    printf("  Nodo-i: %u | Tamano: %llu bytes | Bloques de datos: %u | "
           "Bloques de indices: %u | Nivel: %s\n",
           num_inodo, (unsigned long long)tam, ino.bloques_datos, ino.bloques_indices,
           nivel_direccionamiento(ino.bloques_datos));
    rc = 0;
    goto salir;

deshacer_todo:
    fprintf(stderr, "Se revierte la operacion: se liberan %u bloques reservados.\n", res.n);
    deshacer(&d, &res);

salir:
    free(res.lista);
    if (in) fclose(in);
    if (disco_cerrar(&d) != 0) rc = 1;
    return rc;
}

/* ============================ COPIAR vr ============================ */

typedef struct {
    FILE    *out;
    uint64_t restantes;
} CtxExtraer;

static int visitar_extraer(Disco *d, uint32_t logico, uint32_t fisico, void *p)
{
    CtxExtraer *c = (CtxExtraer *)p;
    uint8_t buf[TAM_BLOQUE];
    if (!es_bloque_de_datos(d, fisico)) {
        fprintf(stderr, "Error: el bloque logico %u apunta a un bloque invalido (%u)\n",
                logico, fisico);
        return -1;
    }
    if (leer_bloque(d, fisico, buf) != 0) return -1;
    size_t n = c->restantes < TAM_BLOQUE ? (size_t)c->restantes : TAM_BLOQUE;
    if (fwrite(buf, 1, n, c->out) != n) {
        fprintf(stderr, "Error: no se pudo escribir en el archivo destino (%s)\n",
                strerror(errno));
        return -1;
    }
    c->restantes -= n;
    return 0;
}

int cmd_copiar_vr(const char *ruta_disco, const char *origen, const char *destino)
{
    if (validar_nombre_virtual(origen) != 0) return 1;

    Disco d;
    if (disco_abrir(&d, ruta_disco) != 0) return 1;
    int rc = 1;

    int64_t idx = dir_buscar(&d, origen);
    if (idx == -1) {
        fprintf(stderr, "Error: el archivo '%s' no existe en el disco virtual\n", origen);
        goto salir;
    }
    if (idx < 0) goto salir;

    EntradaDir e;
    Inodo ino;
    if (dir_leer_entrada(&d, (uint32_t)idx, &e) != 0) goto salir;
    if (inodo_leer(&d, e.inodo, &ino) != 0) goto salir;
    if (ino.estado != 1) {
        fprintf(stderr, "Error: el nodo-i %u de '%s' no esta ocupado (disco inconsistente)\n",
                e.inodo, origen);
        goto salir;
    }
    if (ino.bloques_datos != bloques_para_bytes(ino.tam_bytes) ||
        ino.bloques_datos > MAX_BLOQUES_ARCHIVO) {
        fprintf(stderr, "Error: metadatos inconsistentes en el nodo-i %u\n", e.inodo);
        goto salir;
    }

    FILE *out = fopen(destino, "wb");
    if (!out) {
        fprintf(stderr, "Error: no se pudo crear '%s' (%s)\n", destino, strerror(errno));
        goto salir;
    }
    CtxExtraer ctx = { out, ino.tam_bytes };
    int r = inodo_recorrer(&d, &ino, visitar_extraer, &ctx);
    if (fclose(out) != 0) r = -1;
    if (r != 0 || ctx.restantes != 0) {
        fprintf(stderr, "Error: la extraccion de '%s' fallo; se elimina '%s'\n", origen, destino);
        remove(destino);
        goto salir;
    }

    printf("Copiado '%s' -> '%s' (virtual -> real): %u bytes, %u bloques de datos\n",
           origen, destino, ino.tam_bytes, ino.bloques_datos);
    rc = 0;

salir:
    if (disco_cerrar(&d) != 0) rc = 1;
    return rc;
}

/* ============================== BORRAR ============================== */

int cmd_borrar(const char *ruta_disco, const char *nombre)
{
    if (validar_nombre_virtual(nombre) != 0) return 1;

    Disco d;
    if (disco_abrir(&d, ruta_disco) != 0) return 1;
    int rc = 1;

    int64_t idx = dir_buscar(&d, nombre);
    if (idx == -1) {
        fprintf(stderr, "Error: el archivo '%s' no existe en el disco virtual\n", nombre);
        goto salir;
    }
    if (idx < 0) goto salir;

    EntradaDir e;
    Inodo ino;
    if (dir_leer_entrada(&d, (uint32_t)idx, &e) != 0) goto salir;
    if (inodo_leer(&d, e.inodo, &ino) != 0) goto salir;

    uint32_t datos = ino.bloques_datos, indices = ino.bloques_indices;

    /* Pasos 1-3: liberar datos e indices (directos, simple, doble) */
    int64_t liberados = inodo_liberar_bloques(&d, &ino);

    /* Paso 4: nodo-i, bitmap de nodos-i, directorio y superbloque */
    uint32_t num_inodo = e.inodo;
    memset(&ino, 0, sizeof(ino));
    if (inodo_escribir(&d, num_inodo, &ino) != 0) goto salir;
    if (bitmap_inodo_poner(&d, num_inodo, 0) != 0) goto salir;
    memset(&e, 0, sizeof(e));
    if (dir_escribir_entrada(&d, (uint32_t)idx, &e) != 0) goto salir;
    if (d.sb.inodos_libres < d.sb.total_inodos) d.sb.inodos_libres++;
    d.sb_sucio = 1;

    printf("Archivo '%s' borrado: nodo-i %u liberado, %lld bloques liberados "
           "(%u de datos + %u de indices)\n",
           nombre, num_inodo, (long long)liberados, datos, indices);
    if ((uint64_t)liberados != (uint64_t)datos + indices)
        fprintf(stderr, "Advertencia: se esperaban %u bloques liberados\n", datos + indices);
    rc = 0;

salir:
    if (disco_cerrar(&d) != 0) rc = 1;
    return rc;
}

/* ============================== LISTAR ============================== */

int cmd_listar(const char *ruta_disco)
{
    Disco d;
    if (disco_abrir(&d, ruta_disco) != 0) return 1;
    int rc = 1;

    printf("Disco virtual: %s  (N = %u bloques de %u bytes, %.2f MB)\n\n",
           ruta_disco, d.sb.total_bloques, d.sb.tam_bloque,
           d.sb.total_bloques * (double)d.sb.tam_bloque / (1024.0 * 1024.0));

    const char *linea =
        "------------------------------------------------------------------------------------------------------------";
    printf("%s\n", linea);
    printf("%-27s %7s %15s %10s %10s %-12s %-19s\n",
           "Nombre", "Nodo-i", "Tamano (bytes)", "Bloq.datos", "Bloq.indic", "Nivel",
           "Fecha de creacion");
    printf("%s\n", linea);

    uint32_t archivos = 0;
    uint64_t bytes_total = 0, datos_total = 0, indices_total = 0;
    for (uint32_t i = 0; i < d.sb.entradas_directorio; i++) {
        EntradaDir e;
        if (dir_leer_entrada(&d, i, &e) != 0) goto salir;
        if (e.nombre[0] == '\0') continue;
        Inodo ino;
        if (inodo_leer(&d, e.inodo, &ino) != 0) goto salir;
        char fecha[32];
        formatear_fecha(ino.fecha_creacion, fecha, sizeof(fecha));
        printf("%-27s %7u %15u %10u %10u %-12s %-19s\n",
               e.nombre, e.inodo, ino.tam_bytes, ino.bloques_datos, ino.bloques_indices,
               nivel_direccionamiento(ino.bloques_datos), fecha);
        archivos++;
        bytes_total   += ino.tam_bytes;
        datos_total   += ino.bloques_datos;
        indices_total += ino.bloques_indices;
    }
    if (archivos == 0) printf("(el disco virtual no contiene archivos)\n");
    printf("%s\n", linea);
    printf("Archivos: %u | Bytes almacenados: %llu | Bloques de datos: %llu | "
           "Bloques de indices: %llu\n\n",
           archivos, (unsigned long long)bytes_total,
           (unsigned long long)datos_total, (unsigned long long)indices_total);

    /* Resumen de recursos */
    uint64_t libres_bytes = (uint64_t)d.sb.bloques_libres * TAM_BLOQUE;
    printf("Resumen de ocupacion:\n");
    printf("  Nodos-i libres/totales : %u / %u\n", d.sb.inodos_libres, d.sb.total_inodos);
    printf("  Bloques libres/totales : %u / %u (area de datos)\n",
           d.sb.bloques_libres, d.sb.total_bloques_datos);
    printf("  Espacio disponible     : %llu bytes (%llu KB, %.2f MB)\n",
           (unsigned long long)libres_bytes, (unsigned long long)(libres_bytes / 1024),
           libres_bytes / (1024.0 * 1024.0));

    /* Archivo mas grande que todavia cabe (considerando bloques de indices) */
    uint32_t cabe = d.sb.bloques_libres < MAX_BLOQUES_ARCHIVO
                    ? d.sb.bloques_libres : MAX_BLOQUES_ARCHIVO;
    while (cabe > 0 && cabe + bloques_indice_necesarios(cabe) > d.sb.bloques_libres) cabe--;
    printf("  Archivo maximo que cabe: %llu bytes (%.2f MB)\n",
           (unsigned long long)cabe * TAM_BLOQUE, cabe / 1024.0);

    /* Verificacion de consistencia: bitmap vs superbloque */
    uint32_t ocupados;
    if (bitmap_datos_contar_ocupados(&d, &ocupados) == 0) {
        uint32_t esperado = d.sb.total_bloques_datos - d.sb.bloques_libres;
        if (ocupados == esperado && (uint64_t)ocupados == datos_total + indices_total)
            printf("  Consistencia           : OK (bitmap = superbloque = %u bloques ocupados)\n",
                   ocupados);
        else
            printf("  Consistencia           : ERROR (bitmap: %u ocupados, superbloque: %u, "
                   "nodos-i: %llu)\n", ocupados, esperado,
                   (unsigned long long)(datos_total + indices_total));
    }
    rc = 0;

salir:
    if (disco_cerrar(&d) != 0) rc = 1;
    return rc;
}
