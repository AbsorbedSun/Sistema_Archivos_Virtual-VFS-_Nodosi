# Sistema de Archivos Virtual (VFS) basado en nodos-i

Proyecto final de Sistemas Operativos (ESCOM - IPN). Es un sistema de archivos plano guardado dentro de un solo archivo binario (`.vfs`). Usa bloques de **1 KB**, apuntadores de 4 bytes, asignación indexada con nodos-i (10 directos + indirecto simple + indirecto doble) y mapas de bits.

## Compilar y ejecutar

```bash
make                 # genera ./vfs
./pruebas.sh         # 46 pruebas automáticas (o: make pruebas)
./pruebas_pdf.sh     # prueba guiada con los casos del PDF (o: make pruebas-pdf)
```

```bash
./vfs formatear <archivo_disco> <tamano_MB> [-f]     # -f puede ir en cualquier posicion
./vfs copiar rv <archivo_disco> <archivo_real> <nombre_virtual>
./vfs copiar vr <archivo_disco> <nombre_virtual> <archivo_real>
./vfs borrar <archivo_disco> <nombre_virtual>
./vfs listar <archivo_disco>
```

Ejemplo con el disco de pruebas de 100 MB:

```bash
./vfs formatear disco.vfs 100
./vfs copiar rv disco.vfs ./foto.jpg foto.jpg
./vfs copiar vr disco.vfs foto.jpg ./copia.jpg
sha256sum foto.jpg copia.jpg      # deben coincidir
./vfs listar disco.vfs
./vfs borrar disco.vfs foto.jpg
```

## Estructura del código

```
vfs_nodos_i/
├── Makefile
├── pruebas.sh               46 pruebas automáticas
├── pruebas_pdf.sh           prueba guiada: disco de 8 MB, archivos pequeño, mediano y grande
├── include/                 interfaces públicas (.h)
│   ├── estructuras.h        constantes y estructuras en disco (Superbloque, Inodo, Entrada)
│   ├── util.h               error()
│   ├── disco.h              abrir/crear/cerrar el .vfs, leer/escribir por bloque
│   ├── bitmap.h             mapas de bits, reservar/liberar nodos-i y bloques
│   ├── inodo.h              nodos-i, bloque_de(), inodo_liberar()
│   ├── directorio.h         directorio raíz plano
│   └── comandos.h           las operaciones de consola
└── src/                     implementaciones (.c)
    ├── util.c  disco.c  bitmap.c  inodo.c  directorio.c
    ├── cmd_formatear.c  cmd_copiar.c  cmd_borrar.c  cmd_listar.c
    └── main.c
```

Los módulos están organizados por capas. Cada capa solo usa a las que tiene debajo:

```
            main.c
              │
   cmd_formatear / cmd_copiar / cmd_borrar / cmd_listar     (comandos.h)
              │
      directorio        inodo                               (directorio.h, inodo.h)
              │           │
              │        bitmap                               (bitmap.h)
              │           │
              └──── disco ┘                                 (disco.h: lseek/read/write)
                      │
                estructuras.h + util.h
```

- Cada `.h` expone solo la interfaz pública del módulo. Las funciones auxiliares internas son `static` dentro de su `.c`.
- Los contadores del superbloque (`inodos_libres`, `bloques_libres`) solo se modifican dentro de `bitmap.c`. Así no pueden quedar desfasados respecto al bitmap.
- El `Makefile` compila cada `.c` a `obj/` y genera las dependencias de los `.h` de forma automática (`-MMD`). Por eso, si cambias un encabezado, solo se recompilan los archivos que lo usan.

### Las dos funciones clave (en `src/inodo.c`)

- **`bloque_de(d, ino, i, crear)`**: traduce el bloque lógico `i` del archivo a su bloque físico. Si `i` está entre 0 y 9 usa los directos; entre 10 y 265, el indirecto simple; de 266 en adelante, el indirecto doble. Con `crear=1` reserva en el camino los bloques de datos e índices que falten (lo usa `copiar rv`); con `crear=0` solo lee (lo usa `copiar vr`).
- **`liberar(d, bloque, nivel)`**: es recursiva. Con nivel 0 libera un bloque de datos; con nivel 1, un bloque de índices junto con sus datos; con nivel 2, el indirecto doble completo. Siempre libera primero lo que apunta el bloque y al final el bloque mismo, como pide la especificación.

## Distribución de un disco de 100 MB (N = 102,400 bloques)

| Región | Bloques | Cantidad |
|---|---|---|
| 1. Superbloque | 0 | 1 |
| 2. Bitmap de nodos-i | 1 | 1 |
| 3. Bitmap de datos | 2 – 14 | 13 (102,400 bits / 8,192 bits por bloque) |
| 4. Tabla de nodos-i | 15 – 22 | 8 (128 nodos-i × 64 B) |
| 5. Directorio raíz | 23 – 26 | 4 (128 entradas × 32 B) |
| 6. Área de datos | 27 – 102,399 | 102,373 |

**Nodo-i de 64 bytes** (16 por bloque, la tabla ocupa 8 bloques, como recomienda la especificación):

| Bytes | Campo |
|---|---|
| 4 | `estado` (1 bit) + `bloques_datos` (31 bits), en un mismo `uint32_t` |
| 4 | `tam_bytes` (`uint32_t`) |
| 8 | `fecha_creacion` (`int64_t`) |
| 40 | `directos[10]` |
| 4 | `indirecto_simple` |
| 4 | `indirecto_doble` |

Los campos que pide la especificación suman 4 + 4 + 8 + 48 = 64 bytes sin contar el estado. Para que el estado (0/1) quepa, ocupa 1 bit del mismo `uint32_t` que `bloques_datos`. Con 31 bits se pueden contar hasta 2,147,483,647 bloques, y el máximo real es 65,802. Los bloques de índices no se guardan en el nodo-i: se calculan a partir de `bloques_datos` con `bloques_indice_para()`.

Los bloques de índices se llenan con ceros cuando se reservan. Por eso un apuntador en `0` siempre significa "sin asignar".

Un apuntador con valor `0` significa "sin asignar". No hay ambigüedad porque el bloque 0 es el superbloque y nunca es un bloque de datos.

## Capacidad y mensajes de error

- Máximo por archivo: 10 + 256 + 256 × 256 = **65,802 bloques = 67,381,248 bytes (≈ 64.26 MB)**.
- Un archivo de 64.26 MB también necesita **258 bloques de índices**: 1 del indirecto simple, 1 del doble de nivel 1 y 256 del doble de nivel 2.
- Antes de copiar con `rv` se revisa todo lo siguiente, y el disco no se modifica si algo falla:
  - El archivo no excede la capacidad de un nodo-i. Por ejemplo, un archivo de 100 MB es rechazado con mensaje de error.
  - Hay suficientes bloques libres para los **datos + índices**. Si no, el mensaje dice cuántos se requieren y cuántos faltan.
  - Hay un nodo-i libre y una entrada libre en el directorio.
  - El nombre no está duplicado, no está vacío, no tiene más de 27 caracteres y no contiene `/`.
- Si ocurre un error a mitad de una copia, se liberan todos los bloques ya reservados (rollback).
- Otros errores detectados: archivo que no es un disco VFS (firma mágica), disco truncado, archivo virtual inexistente, tamaño de formateo inválido o insuficiente para las regiones de control más un área mínima de datos, y confirmación antes de sobrescribir un disco (`-f` la omite).
- Validaciones contra discos corruptos: número de nodo-i fuera de rango, nodo-i no ocupado o con tamaño y bloques que no concuerdan, y apuntadores que no caen en el área de datos. En esos casos `copiar vr` aborta y no deja un archivo a medias.

## Restricción de memoria

El `.vfs` nunca se carga completo en RAM. En memoria solo están el superbloque y, como mucho, un bloque de 1 KB a la vez. Cada acceso usa `lseek` para posicionarse en el bloque o estructura exacta (incluso cada apuntador de 4 bytes de un bloque de índices se lee y escribe directamente en su posición).

## Liberación (`borrar`)

Sigue el orden de la especificación: primero `directos[0..9]`; luego los datos del indirecto simple y el propio bloque simple; luego, por cada bloque de nivel 2, sus datos y el bloque mismo, y al final el bloque de nivel 1. Después se libera el nodo-i en su bitmap, se limpia la entrada del directorio y se actualizan los contadores del superbloque.

`listar` incluye una línea de **Consistencia** que cuenta los bits ocupados del bitmap y los compara con el superbloque y con la suma de bloques de todos los nodos-i. Sirve para demostrar que no hay fugas después de varios ciclos de escritura y borrado.

## Prueba guiada con los casos del PDF

`./pruebas_pdf.sh` repite paso a paso la prueba de la especificación y muestra cada comando con su salida:

1. Formatea `sistema.vfs` de 8 MB y comprueba que mida 8,388,608 bytes.
2. Crea `peq.bin` (8,192 B), `med.bin` (51,200 B) y `gde.bin` (512,000 B).
3. Los copia al disco virtual con `copiar rv`.
4. Con `listar`, verifica que usen los niveles Directo, Ind. simple e Ind. doble.
5. Los extrae con `copiar vr` y compara el `sha256sum` de cada original con su copia.
6. Borra los tres y verifica que `listar` muestre `128 / 128` nodos-i libres, `8177 / 8177` bloques libres y `Consistencia : OK`.

Por defecto trabaja en una carpeta temporal que se borra al terminar. Con `./pruebas_pdf.sh --conservar` deja el disco y los archivos en `prueba_pdf/` para revisarlos.
