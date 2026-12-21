// tests/test_lexer.c
// Prueba aislada del lexer: imprime cada token de una entrada fija.
#include <stdio.h>
#include <string.h>
#include "lexer.h"

int main(void) {
    const char *src = "capa 层 regla color: #FF0000; cal(120 * idx())";
    LexerCtx ctx;
    lexer_init(&ctx, src, strlen(src));
    for (;;) {
        Token t = lexer_next(&ctx);
        if (t.code == TOKEN_EOF) break;
        printf("code=0x%02X len=%u text='%.*s'\n",
               t.code, t.len, t.len, t.start ? t.start : "");
        if (t.code == TOKEN_ERROR) { printf("ERROR\n"); return 1; }
    }
    return 0;
}
