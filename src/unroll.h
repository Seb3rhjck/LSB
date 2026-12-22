// unroll.h
#pragma once
#include "ast.h"

#define UNROLL_MAX_ITER 256

// Desenrolla bucles, aplana capas y calcula cada regla cal(...) en su iteración.
// Devuelve una nueva raíz AST_LAYER "root" o NULL (mensaje en stderr).
Node *unroll_transform(const Node *root);
