// emit.h
#pragma once
#include <stdio.h>
#include "ast.h"

// Escribe el AST plano en formato .lsb (REV2). Devuelve 1 si tuvo éxito.
int emit_write(const Node *root, FILE *out);
