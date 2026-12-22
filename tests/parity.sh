#!/bin/sh
# 1. Los tres idiomas deben producir el mismo .lsb (paridad).
# 2. Ese .lsb debe coincidir con la referencia versionada (regresión).
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BIN="$ROOT/src/lyc2lsb"
DEMO="$ROOT/demo"
GOLD="$ROOT/tests/golden/mandala.lsb"

for lang in es en zh; do
  "$BIN" "$DEMO/mandala.$lang.lyc" "$DEMO/mandala.$lang.lsb"
done

cmp "$DEMO/mandala.es.lsb" "$DEMO/mandala.en.lsb" && echo "PARIDAD es = en"
cmp "$DEMO/mandala.es.lsb" "$DEMO/mandala.zh.lsb" && echo "PARIDAD es = zh"
cmp "$DEMO/mandala.es.lsb" "$GOLD"               && echo "REGRESIÓN contra golden OK"
echo "PARIDAD Y REGRESIÓN OK"
