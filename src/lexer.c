// lexer.c
// Tokenizador tri-idioma. Los bytes UTF-8 (>= 0x80) forman parte de identificadores.
// Un número puede tener punto decimal (45.5deg) y se tokeniza como una sola unidad;
// el parser separa número y unidad.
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

static int is_digit_char(char c) {
    return c >= '0' && c <= '9';
}

void lexer_init(LexerCtx *ctx, const char *src, size_t len) {
    ctx->cursor = src;
    ctx->end    = src + len;
    ctx->line   = 1;
    ctx->col    = 1;
}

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

    size_t clen = color_len(start, ctx->end);
    if (clen > 0) {
        t.code  = TOKEN_COLOR;
        t.start = start;
        t.len   = (uint8_t)clen;
        ctx->cursor += clen;
        ctx->col    += (uint16_t)clen;
        return t;
    }

    if (*start == '%') {
        t.code  = TOKEN_PERCENT;
        t.start = start;
        t.len   = 1;
        ctx->cursor++;
        ctx->col++;
        return t;
    }

    if (char_class(*start) == CC_SYMBOL) {
        t.start = start;
        t.len   = 1;
        t.code  = (uint8_t)*start;
        ctx->cursor++;
        ctx->col++;
        return t;
    }

    // Identificador, palabra clave o número con unidad (ej. 16px, 45.5deg)
    int numeric = is_digit_char(*start);
    while (ctx->cursor < ctx->end) {
        char c = *ctx->cursor;
        if (char_class(c) == CC_IDENT) {
            ctx->cursor++;
            ctx->col++;
            continue;
        }
        if (numeric && c == '.' && ctx->cursor + 1 < ctx->end &&
            is_digit_char(ctx->cursor[1])) {
            ctx->cursor++;
            ctx->col++;
            continue;
        }
        break;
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
    return t;
}
