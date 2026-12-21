// lexer.c
// Tokenizador tri-idioma. Los bytes UTF-8 (>= 0x80) forman parte de identificadores,
// así que los lexemas en chino son identificadores de varios bytes.
#include "lexer.h"
#include "lexer_hash.h"
#include <ctype.h>
#include <string.h>

typedef enum { CC_END, CC_SPACE, CC_IDENT, CC_SYMBOL } CharClass;

static CharClass char_class(char c) {
    unsigned char u = (unsigned char)c;
    if (c == '\0') return CC_END;
    if (isspace(u)) return CC_SPACE;
    if (u >= 0x80 || c == '_' || isalnum(u)) return CC_IDENT;
    return CC_SYMBOL;
}

void lexer_init(LexerCtx *ctx, const char *src, size_t len) {
    ctx->cursor = src;
    ctx->end    = src + len;
    ctx->line   = 1;
    ctx->col    = 1;
}

// Búsqueda binaria sobre LEX_MAP (ordenado por bytes, luego longitud)
static uint8_t lookup_keyword(const char *start, uint8_t len) {
    int lo = 0, hi = (int)LEX_MAP_SIZE - 1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        const LexEnt *e = &LEX_MAP[mid];
        size_t common = len < e->len ? len : e->len;
        int cmp = memcmp(e->lex, start, common);
        if (cmp == 0) cmp = (int)e->len - (int)len;
        if (cmp == 0) return e->code;
        if (cmp < 0) lo = mid + 1;
        else         hi = mid - 1;
    }
    return TOKEN_UNKNOWN;
}

// Longitud de un color #RGB o #RRGGBB; 0 si no lo es
static size_t color_len(const char *p, const char *end) {
    if (p >= end || *p != '#') return 0;
    const char *q = p + 1;
    while (q < end && isxdigit((unsigned char)*q)) q++;
    size_t digits = (size_t)(q - p - 1);
    return (digits == 3 || digits == 6) ? (size_t)(q - p) : 0;
}

Token lexer_next(LexerCtx *ctx) {
    Token t = {TOKEN_EOF, ctx->line, ctx->col, NULL, 0};

    while (ctx->cursor < ctx->end && char_class(*ctx->cursor) == CC_SPACE) {
        if (*ctx->cursor == '\n') { ctx->line++; ctx->col = 1; }
        else                      { ctx->col++; }
        ctx->cursor++;
    }
    if (ctx->cursor >= ctx->end) return t;

    const char *start = ctx->cursor;

    // Color #RGB / #RRGGBB
    size_t clen = color_len(start, ctx->end);
    if (clen > 0) {
        t.code  = TOKEN_COLOR;
        t.start = start;
        t.len   = (uint8_t)clen;
        ctx->cursor += clen;
        ctx->col    += (uint16_t)clen;
        return t;
    }

    // Símbolo de 1 byte
    if (char_class(*start) == CC_SYMBOL) {
        t.start = start;
        t.len   = 1;
        t.code  = (uint8_t)*start;
        ctx->cursor++;
        ctx->col++;
        return t;
    }

    // Identificador o palabra clave
    while (ctx->cursor < ctx->end && char_class(*ctx->cursor) == CC_IDENT) {
        ctx->cursor++;
        ctx->col++;
    }
    size_t raw = (size_t)(ctx->cursor - start);
    if (raw > LEX_MAX_IDENT) {
        t.code  = TOKEN_ERROR;
        t.start = start;
        t.len   = 0;
        return t;
    }

    uint8_t len = (uint8_t)raw;
    t.start = start;
    t.len   = len;
    t.code  = lookup_keyword(start, len);
    if (t.code == TOKEN_UNKNOWN) t.code = TOKEN_UNKNOWN; // identificador de usuario
    return t;
}
