// main.c
// Uso: lyc2lsb entrada.lyc salida.lsb
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "emit.h"
#include "lexer.h"
#include "parser.h"
#include "unroll.h"

#define VERSION "lyc2lsb 0.2"
#define MAX_SOURCE  65536
#define MAX_TOKENS  4096

static Token tokens[MAX_TOKENS];

static char *read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return NULL; }

    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long len = ftell(f);
    if (len < 0 || len > MAX_SOURCE) {
        fprintf(stderr, "Archivo fuera de rango (máx. %d bytes)\n", MAX_SOURCE);
        fclose(f);
        return NULL;
    }
    rewind(f);

    char *buf = malloc((size_t)len + 1);
    if (!buf) { perror("malloc"); fclose(f); return NULL; }

    size_t got = fread(buf, 1, (size_t)len, f);
    fclose(f);
    if (got != (size_t)len) {
        fprintf(stderr, "Error al leer %s\n", path);
        free(buf);
        return NULL;
    }
    buf[len] = '\0';
    *out_len = (size_t)len;
    return buf;
}

int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "-V") == 0) {
        printf("%s\n", VERSION);
        return 0;
    }
    if (argc != 3) {
        fprintf(stderr, "Uso: %s entrada.lyc salida.lsb\n", argv[0]);
        fprintf(stderr, "       %s -V\n", argv[0]);
        return 1;
    }

    const char *in_path  = argv[1];
    const char *out_path = argv[2];

    size_t src_len = 0;
    char *src = read_file(in_path, &src_len);
    if (!src) return 1;

    LexerCtx ctx;
    lexer_init(&ctx, src, src_len);
    uint16_t n = 0;
    for (;;) {
        Token t = lexer_next(&ctx);
        if (t.code == TOKEN_ERROR) {
            fprintf(stderr, "%s:%u:%u: error léxico\n", in_path, t.line, t.col);
            free(src);
            return 1;
        }
        if (n >= MAX_TOKENS) {
            fprintf(stderr, "%s: demasiados tokens (máx. %d)\n", in_path, MAX_TOKENS);
            free(src);
            return 1;
        }
        tokens[n++] = t;
        if (t.code == TOKEN_EOF) break;
    }

    Node *ast = parser_parse(tokens, n);
    if (!ast) { free(src); return 1; }

    Node *flat = unroll_transform(ast);
    if (!flat) { free(src); return 1; }

    FILE *out = fopen(out_path, "wb");
    if (!out) {
        perror(out_path);
        free(src);
        return 1;
    }
    int ok = emit_write(flat, out);
    if (fclose(out) != 0) ok = 0;
    free(src);

    if (!ok) {
        fprintf(stderr, "Error al escribir %s\n", out_path);
        remove(out_path);
        return 1;
    }
    return 0;
}
