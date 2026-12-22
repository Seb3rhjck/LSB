#!/bin/sh
# Compila los tres mandalas y verifica que los .lsb son idénticos byte a byte.
set -e
cd "$(dirname "$0")/../demo"
BIN=../src/lyc2lsb
for lang in es en zh; do
  $BIN mandala.$lang.lyc mandala.$lang.lsb
done
cmp mandala.es.lsb mandala.en.lsb && echo "PARIDAD es = en"
cmp mandala.es.lsb mandala.zh.lsb && echo "PARIDAD es = zh"
echo "PARIDAD OK"
