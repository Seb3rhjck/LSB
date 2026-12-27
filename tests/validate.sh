#!/bin/sh
# Pruebas del validador. Válidos: código 0. Corrupciones: código 1 y mensaje esperado.
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
TMP="$ROOT/tests/.validate-tmp"
mkdir -p "$TMP"
BIN="$TMP/lsb_validate"
GOLD="$ROOT/tests/golden/mandala.lsb"
LYC2LSB="$ROOT/src/lyc2lsb"

clang -std=c99 -Wall -Wextra -pedantic -O2 -o "$BIN" "$ROOT/validator/lsb_validate.c" || exit 1

ok=0; bad=0

want_valid() {
  if "$BIN" "$1" > /dev/null 2>&1; then ok=$((ok+1))
  else echo "FALLA (debía ser válido): $2"; "$BIN" "$1"; bad=$((bad+1)); fi
}

# want_invalid <archivo> <texto esperado en el mensaje> <nombre>
want_invalid() {
  msg=$("$BIN" "$1" 2>&1 > /dev/null); rc=$?
  if [ "$rc" -ne 1 ]; then
    echo "FALLA (código $rc, se esperaba 1): $3"; bad=$((bad+1))
  elif echo "$msg" | grep -q "$2"; then
    ok=$((ok+1))
  else
    echo "FALLA (motivo distinto): $3"; echo "   esperado: $2"; echo "   obtenido: $msg"; bad=$((bad+1))
  fi
}

# patch <offset> <byte en octal> <nombre>: copia el golden y cambia un byte
patch() {
  cp "$GOLD" "$TMP/$3.lsb"
  printf "$2" | dd of="$TMP/$3.lsb" bs=1 seek="$1" conv=notrunc 2>/dev/null
  echo "$TMP/$3.lsb"
}

# Válidos
want_valid "$GOLD" "golden del mandala"
for l in es en zh; do
  [ -f "$ROOT/demo/mandala.$l.lsb" ] && want_valid "$ROOT/demo/mandala.$l.lsb" "mandala $l"
done
printf 'capa a { regla x: 16px; regla y: -10vw; regla z: 45.5deg; regla w: 50%%; regla v: 5; }\n' > "$TMP/real.lyc"
"$LYC2LSB" "$TMP/real.lyc" "$TMP/real.lsb" > /dev/null && want_valid "$TMP/real.lsb" "compilación con medidas"

# Corrupciones: archivo, mensaje esperado, nombre
want_invalid "$(patch 0 '\130' magia)" "magia distinta" "magia distinta"
want_invalid "$(patch 3 '\002' version)" "versión no soportada" "versión 2"
want_invalid "$(patch 4 '\017' node_count)" "" "node_count incorrecto"
want_invalid "$(patch 6 '\060' primer_nodo_end)" "primer nodo debe ser LAYER" "primer nodo LAYER_END"
want_invalid "$(patch 18 '\047' variante_7)" "variante de regla reservada" "variante reservada 7"
want_invalid "$(patch 19 '\011' name_fuera_de_rango)" "fuera de la tabla" "name_id fuera de la tabla"
want_invalid "$(patch 36 '\020' capa_sin_nombre)" "LAYER sin nombre" "LAYER_END convertido en LAYER"
want_invalid "$(patch 94 '\006' offset_malo)" "" "offset de cadena incorrecto"
want_invalid "$(patch 139 '\061' cadena_duplicada)" "cadena duplicada" "cadena duplicada item_1"
want_invalid "$(patch 140 '\170' sin_terminador)" "" "última cadena sin terminador"

# Estructurales
head -c 100 "$GOLD" > "$TMP/truncado.lsb"
want_invalid "$TMP/truncado.lsb" "" "archivo truncado"
cp "$GOLD" "$TMP/extra.lsb"; printf 'x' >> "$TMP/extra.lsb"
want_invalid "$TMP/extra.lsb" "" "byte sobrante"
: > "$TMP/vacio.lsb"
want_invalid "$TMP/vacio.lsb" "" "archivo vacío"

echo "$ok casos correctos, $bad fallidos"
[ "$bad" -eq 0 ]
