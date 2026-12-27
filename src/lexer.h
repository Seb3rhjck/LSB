// lexer.h
#pragma once
#include <stdint.h>
#include <stddef.h>

#define TOKEN_EOF      0xFF
#define TOKEN_ERROR    0xFE
#define TOKEN_UNKNOWN  0xFD
#define TOKEN_COLOR    0xFC
#define TOKEN_PERCENT  0xFB   // '%' tiene código propio para no chocar con palabras clave
#define LEX_MAX_IDENT  63

typedef struct {
    uint8_t     code;
    uint16_t    line;
    uint16_t    col;
    const char *start;
    uint8_t     len;
} Token;

typedef struct {
    const char *cursor;
    const char *end;
    uint16_t    line;
    uint16_t    col;
} LexerCtx;

void  lexer_init(LexerCtx *ctx, const char *src, size_t len);
Token lexer_next(LexerCtx *ctx);
