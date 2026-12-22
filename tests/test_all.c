// tests/test_all.c
// Pruebas del pipeline: lexer -> parser -> unroll/eval. Sin framework.
// Los mensajes de error que aparecen en stderr en los casos de error son esperados.
#include <stdio.h>
#include <string.h>
#include "ast.h"
#include "lexer.h"
#include "parser.h"
#include "string_table.h"
#include "unroll.h"

static int passes = 0, failures = 0;
static Token toks[4096];

#define CHECK(cond, name) do { \
    if (cond) passes++; \
    else { failures++; printf("FALLA: %s\n", name); } \
} while (0)

// Compila una cadena hasta el árbol desenrollado. NULL ante cualquier error.
static Node *build(const char *src) {
    LexerCtx ctx;
    lexer_init(&ctx, src, strlen(src));
    uint16_t n = 0;
    for (;;) {
        Token t = lexer_next(&ctx);
        if (t.code == TOKEN_ERROR) return NULL;
        if (n >= 4095) return NULL;
        toks[n++] = t;
        if (t.code == TOKEN_EOF) break;
    }
    Node *ast = parser_parse(toks, n);
    if (!ast) return NULL;
    return unroll_transform(ast);
}

// Recoge los valores de todas las reglas con ese nombre, en orden de aparición
static int collect(const Node *n, const char *name, uint32_t *vals, int max) {
    int k = 0;
    for (; n; n = n->next) {
        if (n->type == AST_RULE) {
            const char *s = strtab_get(n->name_id);
            if (s && strcmp(s, name) == 0 && k < max) vals[k++] = n->value;
        }
        k += collect(n->child, name, vals + k, max - k);
    }
    return k;
}

// Número de valores encontrados, o -1 si la compilación falla
static int values_of(const char *src, const char *rule, uint32_t *vals, int max) {
    Node *root = build(src);
    if (!root) return -1;
    return collect(root, rule, vals, max);
}

// Valor único de una regla; 0 si no existe exactamente una
static int value_of(const char *src, const char *rule, uint32_t *out) {
    uint32_t v[2];
    if (values_of(src, rule, v, 2) != 1) return 0;
    *out = v[0];
    return 1;
}

static void test_lexer_languages(void) {
    static const struct { const char *s; uint8_t code; } cases[] = {
        {"layer", 0x10}, {"capa", 0x10}, {"层", 0x10},
        {"rule", 0x20},  {"regla", 0x20}, {"规", 0x20},
        {"loop", 0x30},  {"bucle", 0x30}, {"循环", 0x30},
        {"cal", 0xE0},   {"算", 0xE0},
        {"idx", 0xE1},   {"序", 0xE1},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        LexerCtx ctx;
        lexer_init(&ctx, cases[i].s, strlen(cases[i].s));
        Token t = lexer_next(&ctx);
        CHECK(t.code == cases[i].code && t.len == strlen(cases[i].s), cases[i].s);
    }
}

static void test_color(void) {
    uint32_t v;
    CHECK(value_of("capa a { regla c: #FF0000; }", "c", &v) && v == 0x0000FF,
          "color #FF0000 -> 0x0000FF (R4)");
    CHECK(value_of("capa a { regla c: #3498db; }", "c", &v) && v == 0xDB9834,
          "color #3498db -> 0xDB9834 (R4)");
    CHECK(value_of("capa a { regla c: #fff; }", "c", &v) && v == 0xFFFFFF,
          "color #fff -> 0xFFFFFF");
    CHECK(value_of("capa a { regla c: #0f0; }", "c", &v) && v == 0x00FF00,
          "color #0f0 -> 0x00FF00");
}

static void test_mandala(void) {
    const char *src =
        "capa root { regla color: #FF0000; bucle 3 { "
        "capa item { regla rotate: cal(120 * idx()); } } }";
    uint32_t v[8];
    int k = values_of(src, "rotate", v, 8);
    CHECK(k == 3 && v[0] == 0 && v[1] == 120 && v[2] == 240,
          "mandala rotate = 0, 120, 240");
}

static void test_expressions(void) {
    uint32_t v;
    uint32_t p[4];
    CHECK(value_of("capa a { regla x: cal(2 + 3 * 4); }", "x", &v) && v == 14,
          "precedencia: 2 + 3 * 4 = 14");
    CHECK(value_of("capa a { regla x: cal((2 + 3) * 4); }", "x", &v) && v == 20,
          "paréntesis: (2 + 3) * 4 = 20");
    CHECK(value_of("capa a { regla x: cal(10 - 3 - 2); }", "x", &v) && v == 5,
          "asociatividad izquierda: 10 - 3 - 2 = 5");
    CHECK(value_of("capa a { regla x: cal(20 / 4 / 5); }", "x", &v) && v == 1,
          "asociatividad izquierda: 20 / 4 / 5 = 1");
    CHECK(value_of("capa a { regla x: cal(sqrt(49)); }", "x", &v) && v == 7,
          "sqrt(49) = 7");
    CHECK(value_of("capa a { regla x: cal(pow(2, 10)); }", "x", &v) && v == 1024,
          "pow(2, 10) = 1024");
    CHECK(value_of("capa a { regla x: cal(sin(90)); }", "x", &v) && v == 1000,
          "sin(90) = 1000 (escala x1000)");
    CHECK(value_of("capa a { regla x: cal(cos(0)); }", "x", &v) && v == 1000,
          "cos(0) = 1000 (escala x1000)");
    CHECK(values_of("capa a { bucle 4 { capa i { regla p: cal(progress()); } } }",
                    "p", p, 4) == 4 &&
          p[0] == 0 && p[1] == 250 && p[2] == 500 && p[3] == 750,
          "progress() en 4 iteraciones = 0, 250, 500, 750");
}

static void test_errors(void) {
    CHECK(build("capa a { regla x: cal(1 / 0); }") == NULL,
          "error: división entre cero");
    CHECK(build("capa a { regla x: cal(0 - 1); }") == NULL,
          "error: resultado negativo fuera de uint24");
    CHECK(build("capa a { regla x: cal(foo); }") == NULL,
          "error: variable no declarada");
    CHECK(build("capa a { regla x: cal(sqrt(-4)); }") == NULL,
          "error: sqrt de negativo");
    CHECK(build("capa a { regla x: cal(1 + ); }") == NULL,
          "error: operando ausente");
    CHECK(build("capa a { bucle 0 { capa i { regla x: 1; } } }") == NULL,
          "error: bucle de 0 iteraciones");
    CHECK(build("capa a { bucle 300 { capa i { regla x: 1; } } }") == NULL,
          "error: bucle mayor de 256");
    CHECK(build("capa a { regla x: 12 }") == NULL,
          "error: falta ';'");
    CHECK(build("capa a { regla x: 1;") == NULL,
          "error: falta '}' al final");
    CHECK(build("capa a { regla x: 1; } }") == NULL,
          "error: llave sobrante");
    CHECK(build("capa a { regla length c: #FFF; }") == NULL,
          "error: tipo length con un color");
}

int main(void) {
    test_lexer_languages();
    test_color();
    test_mandala();
    test_expressions();
    test_errors();
    printf("%d pruebas correctas, %d fallidas\n", passes, failures);
    return failures ? 1 : 0;
}
