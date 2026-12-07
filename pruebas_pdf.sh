#!/usr/bin/env bash
# pruebas_pdf.sh - Prueba guiada con los casos de la especificacion:
#   disco de 8 MB (ejemplo del PDF) y archivos pequeno, mediano y grande
#   para validar los tres niveles de direccionamiento.
#
# Uso:  make && ./pruebas_pdf.sh            (borra los archivos al terminar)
#       ./pruebas_pdf.sh --conservar        (deja sistema.vfs y los .bin en ./prueba_pdf/)

set -u
RAIZ=$(cd "$(dirname "$0")" && pwd)
VFS="$RAIZ/vfs"
[ -x "$VFS" ] || { echo "Primero compila con: make"; exit 1; }

if [ "${1:-}" = "--conservar" ]; then
    DIR="$RAIZ/prueba_pdf"; rm -rf "$DIR"; mkdir -p "$DIR"
else
    DIR=$(mktemp -d); trap 'rm -rf "$DIR"' EXIT
fi
cd "$DIR" || exit 1

ok=0; fallas=0
pasa()  { echo "  [OK]    $1"; ok=$((ok+1)); }
falla() { echo "  [FALLA] $1"; fallas=$((fallas+1)); }
paso()  { echo; echo "== $1 =="; }
ejecuta() { echo "\$ $*"; "$@"; }
tam() { stat -c%s "$1" 2>/dev/null || stat -f%z "$1"; }

# Nivel que reporta 'listar' para un archivo virtual
nivel_de() { "$VFS" listar sistema.vfs | awk -v n="$1" '$1 == n { print $6, $7 }' | sed 's/ [0-9-]*$//'; }

paso "Paso 1. Crear el disco de 8 MB"
ejecuta "$VFS" formatear sistema.vfs 8 -f >/dev/null && pasa "disco de 8 MB creado" || falla "formatear"
[ "$(tam sistema.vfs)" = "8388608" ] \
    && pasa "sistema.vfs mide 8,388,608 bytes (8192 bloques de 1 KB)" || falla "tamano del disco"

paso "Paso 2. Crear los archivos de prueba"
crear() { echo "\$ head -c $2 /dev/urandom > $1"; head -c "$2" /dev/urandom > "$1"; }
crear peq.bin 8192       # 8 bloques   -> solo directos
crear med.bin 51200      # 50 bloques  -> indirecto simple
crear gde.bin 512000     # 500 bloques -> indirecto doble
[ "$(tam peq.bin)" = 8192 ] && [ "$(tam med.bin)" = 51200 ] && [ "$(tam gde.bin)" = 512000 ] \
    && pasa "peq.bin (8,192 B), med.bin (51,200 B) y gde.bin (512,000 B) creados" || falla "tamanos de los archivos de prueba"

paso "Paso 3. Copiar al disco virtual (real -> virtual)"
for f in peq med gde; do
    ejecuta "$VFS" copiar rv sistema.vfs "./$f.bin" "$f.bin" || falla "copiar rv $f.bin"
done

paso "Paso 4. Ver el contenido"
ejecuta "$VFS" listar sistema.vfs
[ "$(nivel_de peq.bin)" = "Directo" ]     && pasa "peq.bin usa solo apuntadores directos" || falla "nivel de peq.bin: $(nivel_de peq.bin)"
[ "$(nivel_de med.bin)" = "Ind. simple" ] && pasa "med.bin activa el indirecto simple"    || falla "nivel de med.bin: $(nivel_de med.bin)"
[ "$(nivel_de gde.bin)" = "Ind. doble" ]  && pasa "gde.bin activa el indirecto doble"     || falla "nivel de gde.bin: $(nivel_de gde.bin)"

paso "Paso 5. Sacarlos de vuelta (virtual -> real) y comparar con sha256"
for f in peq med gde; do
    ejecuta "$VFS" copiar vr sistema.vfs "$f.bin" "./${f}_copia.bin" >/dev/null
    ejecuta sha256sum "$f.bin" "${f}_copia.bin"
    a=$(sha256sum < "$f.bin"); b=$(sha256sum < "${f}_copia.bin")
    [ "$a" = "$b" ] && pasa "$f.bin: los dos hashes son identicos" || falla "$f.bin: hashes distintos"
done

paso "Paso 6. Borrar los tres archivos y confirmar que se libero todo"
for f in peq med gde; do
    ejecuta "$VFS" borrar sistema.vfs "$f.bin" || falla "borrar $f.bin"
done
ejecuta "$VFS" listar sistema.vfs
salida=$("$VFS" listar sistema.vfs)
echo "$salida" | grep -q "Nodos-i libres/totales : 128 / 128" \
    && pasa "Nodos-i libres/totales : 128 / 128" || falla "quedaron nodos-i ocupados"
echo "$salida" | grep -q "Bloques libres/totales : 8177 / 8177" \
    && pasa "Bloques libres/totales : 8177 / 8177 (ningun bloque perdido)" || falla "quedaron bloques ocupados"
echo "$salida" | grep -q "Consistencia           : OK" \
    && pasa "Consistencia : OK" || falla "Consistencia con error"

echo
echo "Resultado: $ok verificaciones correctas, $fallas fallidas"
[ "${1:-}" = "--conservar" ] && echo "Los archivos quedaron en: $DIR"
[ $fallas -eq 0 ]
