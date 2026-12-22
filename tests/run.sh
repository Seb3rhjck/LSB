#!/bin/sh
# Compila y ejecuta todas las pruebas con sanitizadores.
set -e
cd "$(dirname "$0")/../src"
clang -g -std=c99 -Wall -Wextra -pedantic -fsanitize=address,undefined -I. \
  -o ../tests/test_all ../tests/test_all.c \
  unroll.c eval.c parser.c lexer.c ast.c string_table.c -lm
../tests/test_all
