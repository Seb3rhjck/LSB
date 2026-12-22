// tests/test_parser.c
// Tokeniza el mandala, parsea y muestra el AST.
#include <stdio.h>
#include <string.h>
#include "lexer.h"
#include "parser.h"
#include "ast.h"

static Token toks[4096];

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

    Node *root = parser_parse(toks, n);
    if (!root) return 1;
    ast_print(root, 0);
    return 0;
}
