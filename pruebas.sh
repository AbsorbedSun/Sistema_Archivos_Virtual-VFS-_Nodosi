#!/usr/bin/env bash
# pruebas.sh - Pruebas automaticas del VFS (disco de 100 MB, bloques de 1 KB)
# Uso: ./pruebas.sh        (requiere haber compilado con 'make')

VFS=./vfs
DISCO=prueba.vfs
TMP=$(mktemp -d)
trap 'rm -rf "$TMP" "$DISCO"' EXIT

ok=0; fallas=0
pasa()  { echo "  [OK]    $1"; ok=$((ok+1)); }
falla() { echo "  [FALLA] $1"; fallas=$((fallas+1)); }

# Crea un archivo aleatorio de N bytes
crear() { head -c "$2" /dev/urandom > "$TMP/$1"; }

# Copia rv, extrae vr y compara sha256
ida_y_vuelta() {
    local nombre=$1
    if ! $VFS copiar rv $DISCO "$TMP/$nombre" "$nombre" >/dev/null; then
        falla "copiar rv $nombre"; return
    fi
    $VFS copiar vr $DISCO "$nombre" "$TMP/$nombre.out" >/dev/null
    local a b
    a=$(sha256sum < "$TMP/$nombre" | cut -d' ' -f1)
    b=$(sha256sum < "$TMP/$nombre.out" | cut -d' ' -f1)
    if [ "$a" = "$b" ]; then pasa "sha256 identico: $nombre ($(stat -c%s "$TMP/$nombre") bytes)"
    else falla "sha256 distinto: $nombre"; fi
}

# Verifica que un comando FALLE y muestre un mensaje
debe_fallar() {
    local desc=$1; shift
    local salida
    if salida=$("$@" 2>&1); then falla "$desc (debio fallar)"
    else pasa "$desc -> $(echo "$salida" | head -1)"; fi
}

consistente() {
    if $VFS listar $DISCO | grep -q "Consistencia           : OK"; then pasa "bitmap consistente ($1)"
    else falla "bitmap inconsistente ($1)"; fi
}

libres() { $VFS listar $DISCO | awk '/Bloques libres\/totales/ {print $4}'; }

echo "== 1. Formateo =="
$VFS formatear -f $DISCO 100 >/dev/null && pasa "formatear 100 MB" || falla "formatear"
[ "$(stat -c%s $DISCO)" = "104857600" ] && pasa "tamano del .vfs = 104857600 bytes" \
                                        || falla "tamano del .vfs"
LIBRES_INI=$(libres)
debe_fallar "formatear tamano 0"        $VFS formatear -f x.vfs 0
debe_fallar "formatear tamano invalido" $VFS formatear -f x.vfs abc
echo n | $VFS formatear $DISCO 100 >/dev/null 2>&1; [ -n "$(libres)" ] && pasa "rechazar sobrescritura con 'n'"

echo "== 2. Escalonamiento de niveles (directos / simple / doble) =="
crear vacio.bin       0
crear peq_1b.bin      1
crear peq_10k.bin     10240        # exactamente 10 bloques: solo directos
crear med_10k1.bin    10241        # 11 bloques: activa indirecto simple
crear med_50k.bin     51200        # ~50 KB
crear med_266.bin     272384       # 266 bloques: llena el indirecto simple
crear gde_267.bin     272385       # 267 bloques: activa indirecto doble
crear gde_500k.bin    512000       # >= 500 KB
crear gde_10m.bin     10485760     # 10 MB
for f in vacio.bin peq_1b.bin peq_10k.bin med_10k1.bin med_50k.bin med_266.bin \
         gde_267.bin gde_500k.bin gde_10m.bin; do
    ida_y_vuelta $f
done
cp /bin/ls "$TMP/ejecutable_ls"; ida_y_vuelta ejecutable_ls
consistente "tras escalonamiento"

echo "== 3. Limites de capacidad =="
crear max_inodo.bin   67381248     # 65,802 bloques: capacidad exacta de un nodo-i
crear max_mas1.bin    67381249     # 1 byte de mas
crear de_100mb.bin    104857600    # archivo de 100 MB
debe_fallar "archivo de 100 MB (excede nodo-i)" $VFS copiar rv $DISCO "$TMP/de_100mb.bin" grande100
debe_fallar "archivo de 64.26 MB + 1 byte"       $VFS copiar rv $DISCO "$TMP/max_mas1.bin" casi
ida_y_vuelta max_inodo.bin
debe_fallar "segundo archivo de 64 MB (sin espacio)" \
            $VFS copiar rv $DISCO "$TMP/max_inodo.bin" otro_max.bin
debe_fallar "nombre duplicado"           $VFS copiar rv $DISCO "$TMP/peq_1b.bin" peq_1b.bin
debe_fallar "nombre > 27 caracteres"     $VFS copiar rv $DISCO "$TMP/peq_1b.bin" nombre_demasiado_largo_para_vfs.txt
debe_fallar "origen real inexistente"    $VFS copiar rv $DISCO "$TMP/no_existe" x
debe_fallar "extraer virtual inexistente" $VFS copiar vr $DISCO no_existe "$TMP/x"
debe_fallar "borrar inexistente"         $VFS borrar $DISCO no_existe
debe_fallar "disco que no es VFS"        $VFS listar "$TMP/peq_10k.bin"
consistente "tras errores (no hubo fugas)"

echo "== 4. Borrado y ciclos de escritura/borrado =="
for f in vacio.bin peq_1b.bin peq_10k.bin med_10k1.bin med_50k.bin med_266.bin \
         gde_267.bin gde_500k.bin gde_10m.bin ejecutable_ls max_inodo.bin; do
    $VFS borrar $DISCO $f >/dev/null || falla "borrar $f"
done
[ "$(libres)" = "$LIBRES_INI" ] && pasa "todos los bloques liberados ($LIBRES_INI libres)" \
                                || falla "fuga de bloques: $(libres) vs $LIBRES_INI"
for ciclo in 1 2 3; do
    ida_y_vuelta gde_10m.bin; ida_y_vuelta med_50k.bin; ida_y_vuelta max_inodo.bin
    $VFS borrar $DISCO med_50k.bin >/dev/null
    ida_y_vuelta gde_500k.bin    # reutiliza huecos (fragmentacion)
    for f in gde_10m.bin max_inodo.bin gde_500k.bin; do $VFS borrar $DISCO $f >/dev/null; done
    [ "$(libres)" = "$LIBRES_INI" ] && pasa "ciclo $ciclo sin fugas" || falla "ciclo $ciclo con fugas"
done

echo "== 5. Llenar el disco hasta agotar el espacio =="
i=0
while $VFS copiar rv $DISCO "$TMP/gde_10m.bin" "relleno_$i" >/dev/null 2>"$TMP/err"; do i=$((i+1)); done
pasa "se copiaron $i archivos de 10 MB; luego: $(head -1 "$TMP/err")"
consistente "disco lleno"
$VFS copiar vr $DISCO relleno_0 "$TMP/r0" >/dev/null
cmp -s "$TMP/r0" "$TMP/gde_10m.bin" && pasa "integridad con disco lleno" || falla "integridad con disco lleno"

echo
echo "Resultado: $ok pruebas correctas, $fallas fallidas"
[ $fallas -eq 0 ]
