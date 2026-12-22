// parser.h
// Parser: Token[] -> AST. Descenso recursivo, sin estado global.
#pragma once
#include <stdint.h>
#include "ast.h"
#include "lexer.h"

// Operaciones de nodos AST_EXPR (campo variant).
// Hijos: LIT, NAME, IDX, PROGRESS no tienen hijos;
// NEG, SIN, COS, SQRT tienen 1; ADD, SUB, MUL, DIV, POW tienen 2.
typedef enum {
    EXPR_LIT = 0x01,   // literal numérico en value
    EXPR_NAME,         // referencia por nombre en name_id
    EXPR_IDX,          // idx()
    EXPR_PROGRESS,     // progress()
    EXPR_NEG,          // -x
    EXPR_ADD,
    EXPR_SUB,
    EXPR_MUL,
    EXPR_DIV,
    EXPR_SIN,
    EXPR_COS,
    EXPR_SQRT,
    EXPR_POW
} ExprOp;

// Devuelve AST_LAYER "root" o NULL si hay error de sintaxis (mensaje en stderr).
// Inicializa el pool de nodos y la tabla de cadenas.
Node *parser_parse(const Token *tokens, uint16_t count);
