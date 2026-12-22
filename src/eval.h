// eval.h
#pragma once
#include <stdint.h>
#include "ast.h"

// Contexto de evaluación: índice de la iteración actual y número total de iteraciones.
typedef struct {
    uint32_t idx;
    uint32_t count;
} EvalCtx;

// Evalúa una expresión AST en compilación. Escribe el resultado uint24 en *out.
// Devuelve 1 si tuvo éxito; 0 con mensaje en stderr si falla.
int eval_expr(const Node *e, EvalCtx c, uint32_t *out);
