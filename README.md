# Sistema de Archivos Virtual (VFS) basado en nodos-i

Proyecto final de Sistemas Operativos (ESCOM - IPN). Es un sistema de archivos plano guardado dentro de un solo archivo binario (`.vfs`). Usa bloques de **1 KB**, apuntadores de 4 bytes, asignación indexada con nodos-i (10 directos + indirecto simple + indirecto doble) y mapas de bits.

## Compilar y ejecutar

```bash
make                 # genera ./vfs
./pruebas.sh         # 46 pruebas automáticas (o: make pruebas)
```

```bash
./vfs formatear [-f] <archivo_disco> <tamano_MB>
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

| Archivo | Responsabilidad |
|---|---|
| `disco.h/.c` | Constantes, estructuras en disco (Superbloque, Inodo, EntradaDir), acceso por bloque con `fseeko/fread/fwrite`, cálculo de regiones |
| `bitmap.h/.c` | Bitmap de nodos-i y bitmap de datos (reservar/liberar/contar) |
| `inodo.h/.c` | Lectura/escritura de nodos-i, cálculo de bloques de índices, recorrido y liberación multinivel |
| `directorio.h/.c` | Directorio raíz plano (buscar, entrada libre) |
| `comandos.h/.c` | `formatear`, `copiar rv`, `copiar vr`, `borrar`, `listar` |
| `main.c` | Lectura de `argc/argv` y despacho de comandos |
| `pruebas.sh` | Pruebas automáticas |

## Distribución de un disco de 100 MB (N = 102,400 bloques)

| Región | Bloques | Cantidad |
|---|---|---|
| 1. Superbloque | 0 | 1 |
| 2. Bitmap de nodos-i | 1 | 1 |
| 3. Bitmap de datos | 2 – 14 | 13 (102,400 bits / 8,192 bits por bloque) |
| 4. Tabla de nodos-i | 15 – 30 | 16 (128 nodos-i × 128 B) |
| 5. Directorio raíz | 31 – 34 | 4 (128 entradas × 32 B) |
| 6. Área de datos | 35 – 102,399 | 102,365 |

**Tamaño del nodo-i.** La especificación *recomienda* nodos-i de 64 bytes, pero los campos que pide no caben en 64: estado + tamaño + bloques + fecha (int64) + 12 apuntadores ya suman 65 bytes o más. Por eso cada nodo-i ocupa **128 bytes**: 72 bytes de campos y el resto de relleno. Así caben exactamente 8 nodos-i por bloque y ninguno queda partido entre dos bloques. El nodo-i también guarda `bloques_indices` para que `listar` lo muestre.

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
- Otros errores detectados: archivo que no es un disco VFS (firma mágica), disco truncado, archivo virtual inexistente, tamaño de formateo inválido, y confirmación antes de sobrescribir un disco (`-f` la omite).

## Restricción de memoria

El `.vfs` nunca se carga completo en RAM. En memoria solo están el superbloque, **un** bloque del bitmap de datos (caché de 1 KB que se escribe al disco antes de cambiar de bloque) y los bloques de índices del archivo que se está procesando. Cada acceso usa `fseeko` para posicionarse en el bloque o estructura exacta.

## Liberación (`borrar`)

Sigue el orden de la especificación: primero `directos[0..9]`; luego los datos del indirecto simple y el propio bloque simple; luego, por cada bloque de nivel 2, sus datos y el bloque mismo, y al final el bloque de nivel 1. Después se libera el nodo-i en su bitmap, se limpia la entrada del directorio y se actualizan los contadores del superbloque.

`listar` incluye una línea de **Consistencia** que cuenta los bits ocupados del bitmap y los compara con el superbloque y con la suma de bloques de todos los nodos-i. Sirve para demostrar que no hay fugas después de varios ciclos de escritura y borrado.
