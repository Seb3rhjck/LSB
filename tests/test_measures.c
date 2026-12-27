// tests/test_measures.c
// Casos de REV3 §6 (ejemplos explícitos) y errores de rango y tipo.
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

static const Node *find_rule(const Node *n, const char *name) {
    for (; n; n = n->next) {
        if (n->type == AST_RULE) {
            const char *s = strtab_get(n->name_id);
            if (s && strcmp(s, name) == 0) return n;
        }
        const Node *r = find_rule(n->child, name);
        if (r) return r;
    }
    return NULL;
}

// Devuelve 1 si compila y la regla x tiene el valor y la variante dados
static int expect_value(const char *src, uint32_t value, uint8_t variant) {
    Node *root = build(src);
    if (!root) return 0;
    const Node *r = find_rule(root, "x");
    return r && r->value == value && r->variant == variant;
}

static void test_examples(void) {
    CHECK(expect_value("capa a { regla x: 16px; }", 0x000100, RULE_LENGTH),
          "16px -> 0x000100 (REV3)");
    CHECK(expect_value("capa a { regla x: 16em; }", 0x001000, RULE_LENGTH),
          "16em -> 0x001000 (REV3)");
    CHECK(expect_value("capa a { regla x: -1px; }", 0xFFFFF0, RULE_LENGTH),
          "-1px -> 0xFFFFF0 (REV3)");
    CHECK(expect_value("capa a { regla x: 45.5deg; }", 0x0011C6, RULE_ANGLE),
          "45.5deg -> 0x0011C6 (REV3)");
    CHECK(expect_value("capa a { regla x: 50%; }", 0x800000, RULE_PERCENT),
          "50% -> 0x800000 (REV3)");
    CHECK(expect_value("capa a { regla x: 100%; }", 0xFFFFFF, RULE_PERCENT),
          "100% -> 0xFFFFFF (REV3)");
}

static void test_more(void) {
    CHECK(expect_value("capa a { regla x: 1rem; }", 0x000100, RULE_LENGTH),
          "1rem = 16px -> 0x000100 (REV3)");
    CHECK(expect_value("capa a { regla x: 10vw; }", 0x0000A1, RULE_LENGTH),
          "10vw -> (10<<4)|1 = 0x0000A1");
    CHECK(expect_value("capa a { regla x: 3vh; }", 0x000032, RULE_LENGTH),
          "3vh -> (3<<4)|2 = 0x000032");
    CHECK(expect_value("capa a { regla x: -90deg; }", 0x006978, RULE_ANGLE),
          "-90deg -> 27000 centigrados = 0x006978");
    CHECK(expect_value("capa a { regla x: 0.5em; }", 0x000080, RULE_LENGTH),
          "0.5em = 8px -> 0x000080");
    CHECK(expect_value("capa a { regla x: 0.5%; }", 0x0147AE, RULE_PERCENT),
          "0.5% -> 0x0147AE");
    CHECK(expect_value("capa a { regla length x: 16px; }", 0x000100, RULE_LENGTH),
          "tipo explícito length coincide con px");
    CHECK(expect_value("capa a { regla angle x: 90deg; }", 9000, RULE_ANGLE),
          "tipo explícito angle coincide con deg");
}

static void test_errors(void) {
    CHECK(build("capa a { regla x: 1.5px; }") == NULL,
          "error: longitud decimal que no es entera en px");
    CHECK(build("capa a { regla x: 101%; }") == NULL,
          "error: porcentaje mayor que 100");
    CHECK(build("capa a { regla x: -5%; }") == NULL,
          "error: porcentaje negativo");
    CHECK(build("capa a { regla x: 600000px; }") == NULL,
          "error: longitud fuera de 20 bits con signo");
    CHECK(build("capa a { regla x: 45foo; }") == NULL,
          "error: unidad desconocida");
    CHECK(build("capa a { regla x: 5; }") != NULL,
          "número sin unidad sigue siendo válido (número)");
    CHECK(build("capa a { regla angle x: 5px; }") == NULL,
          "error: tipo angle con unidad de longitud");
    CHECK(build("capa a { regla length x: 45deg; }") == NULL,
          "error: tipo length con unidad de ángulo");
    CHECK(build("capa a { regla x: -#FF0000; }") == NULL,
          "error: signo menos antes de un color");
    CHECK(build("capa a { regla x: 1.2.3px; }") == NULL,
          "error: número con dos puntos decimales");
}

int main(void) {
    test_examples();
    test_more();
    test_errors();
    printf("%d pruebas de medidas correctas, %d fallidas\n", passes, failures);
    return failures ? 1 : 0;
}
