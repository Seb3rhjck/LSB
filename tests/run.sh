#!/bin/sh
# Compila y ejecuta todas las pruebas con sanitizadores.
set -e
cd "$(dirname "$0")/../src"
SRC="unroll.c eval.c parser.c lexer.c ast.c string_table.c measure.c"
FLAGS="-g -std=c99 -Wall -Wextra -pedantic -fsanitize=address,undefined -I."
clang $FLAGS -o ../tests/test_all ../tests/test_all.c $SRC -lm
../tests/test_all
clang $FLAGS -o ../tests/test_measures ../tests/test_measures.c $SRC -lm
../tests/test_measures
