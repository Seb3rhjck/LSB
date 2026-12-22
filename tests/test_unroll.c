// tests/test_unroll.c
// Parsea el mandala, desenrolla y muestra capas y valores de regla.
#include <stdio.h>
#include <string.h>
#include "ast.h"
#include "lexer.h"
#include "parser.h"
#include "string_table.h"
#include "unroll.h"

static Token toks[4096];

static void dump(const Node *n, int depth) {
    for (; n; n = n->next) {
        if (n->type == AST_LAYER) {
            printf("%*sCAPA %s\n", depth * 2, "", strtab_get(n->name_id));
        } else if (n->type == AST_RULE) {
            printf("%*sREGLA %s = %u\n", depth * 2, "",
                   strtab_get(n->name_id), n->value);
        }
        dump(n->child, depth + 1);
    }
}

int main(void) {
    const char *src =
        "capa root {\n"
        "  regla color: #FF0000;\n"
        "  bucle 3 {\n"
        "    capa item { regla rotate: cal(120 * idx()); }\n"
        "  }\n"
        "}\n";

    LexerCtx ctx;
    lexer_init(&ctx, src, strlen(src));

    uint16_t n = 0;
    for (;;) {
        Token t = lexer_next(&ctx);
        if (t.code == TOKEN_ERROR) {
            fprintf(stderr, "error léxico en línea %u, col %u\n", t.line, t.col);
            return 1;
        }
        toks[n++] = t;
        if (t.code == TOKEN_EOF) break;
    }

    Node *ast = parser_parse(toks, n);
    if (!ast) return 1;

    Node *flat = unroll_transform(ast);
    if (!flat) return 1;

    dump(flat, 0);
    return 0;
}
