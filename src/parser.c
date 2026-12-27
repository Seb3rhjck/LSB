// parser.c
// Descenso recursivo: Token[] -> AST. Sin estado global.
// Medidas: número con unidad (px, vw, vh, em, rem), deg o %, codificadas según REV3 §6.
#include "parser.h"
#include "string_table.h"
#include "measure.h"
#include <ctype.h>
#include <stdio.h>

#define KW_LAYER     0x10
#define KW_ENDLAYER  0x11
#define KW_RULE      0x20
#define KW_TYPE_MIN  0x21   // color
#define KW_TYPE_MAX  0x26   // number
#define KW_LOOP      0x30
#define KW_CAL       0xE0
#define KW_IDX       0xE1
#define KW_PROGRESS  0xE2
#define KW_SIN       0xE3
#define KW_COS       0xE4
#define KW_POW       0xE5
#define KW_SQRT      0xE6

typedef struct {
    const Token *tok;
    uint16_t     count;
    uint16_t     pos;
    int          failed;
} PState;

static const Token *peek(const PState *p) {
    return (p->pos < p->count) ? &p->tok[p->pos] : &p->tok[p->count - 1];
}

static const Token *peek_next(const PState *p) {
    uint16_t i = (uint16_t)(p->pos + 1);
    return (i < p->count) ? &p->tok[i] : &p->tok[p->count - 1];
}

static void advance(PState *p) {
    if (p->pos < p->count && p->tok[p->pos].code != TOKEN_EOF) p->pos++;
}

static void fail(PState *p, const char *msg) {
    if (p->failed) return;
    const Token *t = peek(p);
    fprintf(stderr, "Error de sintaxis en línea %u, col %u: %s\n",
            t->line, t->col, msg);
    p->failed = 1;
}

static int expect(PState *p, uint8_t code, const char *msg) {
    if (peek(p)->code == code) { advance(p); return 1; }
    fail(p, msg);
    return 0;
}

static int is_digits(const Token *t) {
    if (t->code != TOKEN_UNKNOWN || t->len == 0) return 0;
    for (uint8_t i = 0; i < t->len; i++) {
        if (t->start[i] < '0' || t->start[i] > '9') return 0;
    }
    return 1;
}

static int is_name(const Token *t) {
    if (t->code != TOKEN_UNKNOWN || t->len == 0) return 0;
    return !(t->start[0] >= '0' && t->start[0] <= '9');
}

static int is_type_kw(uint8_t c) {
    return c >= KW_TYPE_MIN && c <= KW_TYPE_MAX;
}

static uint8_t type_to_variant(uint8_t c) {
    return (uint8_t)(RULE_COLOR + (c - KW_TYPE_MIN));
}

static uint32_t number_value(PState *p, const Token *t) {
    if (t->len > 9) {
        fail(p, "número demasiado grande");
        return 0;
    }
    uint32_t v = 0;
    for (uint8_t i = 0; i < t->len; i++) {
        v = v * 10 + (uint32_t)(t->start[i] - '0');
    }
    return v;
}

static int hexval(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// Color según R4: R | (G << 8) | (B << 16). #RGB se expande a #RRGGBB.
static uint32_t color_value(const Token *t) {
    uint32_t r, g, b;
    if (t->len == 4) {
        r = (uint32_t)hexval(t->start[1]) * 0x11;
        g = (uint32_t)hexval(t->start[2]) * 0x11;
        b = (uint32_t)hexval(t->start[3]) * 0x11;
    } else {
        r = (uint32_t)(hexval(t->start[1]) * 16 + hexval(t->start[2]));
        g = (uint32_t)(hexval(t->start[3]) * 16 + hexval(t->start[4]));
        b = (uint32_t)(hexval(t->start[5]) * 16 + hexval(t->start[6]));
    }
    return r | (g << 8) | (b << 16);
}

// Una medida empieza con dígito y lleva unidad (letra final) o va seguida de '%'
static int is_measure(const PState *p) {
    const Token *t = peek(p);
    if (t->code != TOKEN_UNKNOWN || t->len == 0) return 0;
    if (t->start[0] < '0' || t->start[0] > '9') return 0;
    if (isalpha((unsigned char)t->start[t->len - 1])) return 1;
    return peek_next(p)->code == TOKEN_PERCENT;
}

static int parse_measure(PState *p, int neg, uint8_t *variant, uint32_t *value) {
    const Token *t = peek(p);
    size_t n = 0;
    while (n < t->len && ((t->start[n] >= '0' && t->start[n] <= '9') || t->start[n] == '.')) n++;
    size_t ulen = t->len - n;

    int64_t num = 0, scale = 1;
    if (!measure_parse_decimal(t->start, n, &num, &scale)) {
        fail(p, "número inválido (máximo 9 dígitos y 4 decimales)");
        return 0;
    }
    const char *err = NULL;
    advance(p);

    if (ulen == 0) {
        if (peek(p)->code != TOKEN_PERCENT) {
            fail(p, "unidad esperada tras el número (px, vw, vh, em, rem, deg o %)");
            return 0;
        }
        advance(p);
        if (!measure_encode_percent(num, scale, neg, value, &err)) {
            fail(p, err);
            return 0;
        }
        *variant = RULE_PERCENT;
        return 1;
    }

    int is_angle = 0, unit = 0, em = 0;
    if (!measure_unit(t->start + n, ulen, &is_angle, &unit, &em)) {
        fail(p, "unidad desconocida (px, vw, vh, em, rem, deg o %)");
        return 0;
    }
    if (is_angle) {
        measure_encode_angle(num, scale, neg, value, &err);
        *variant = RULE_ANGLE;
        return 1;
    }
    if (!measure_encode_length(num, scale, neg, unit, em, value, &err)) {
        fail(p, err);
        return 0;
    }
    *variant = RULE_LENGTH;
    return 1;
}

// ---------- creación de nodos ----------

static Node *new_node(PState *p, uint8_t type) {
    Node *n = ast_alloc(type);
    if (!n) fail(p, "pool de nodos lleno");
    return n;
}

static Node *new_expr(PState *p, ExprOp op) {
    Node *n = new_node(p, AST_EXPR);
    if (n) n->variant = (uint8_t)op;
    return n;
}

static Node *new_binary(PState *p, ExprOp op, Node *l, Node *r) {
    Node *n = new_expr(p, op);
    if (!n) return NULL;
    ast_append_child(n, l);
    ast_append_child(n, r);
    return n;
}

// ---------- expresiones cal ----------

static Node *parse_expr(PState *p);

static Node *parse_primary(PState *p) {
    if (p->failed) return NULL;
    const Token *t = peek(p);
    Node *n = NULL;

    if (is_digits(t)) {
        uint32_t v = number_value(p, t);
        if (p->failed) return NULL;
        advance(p);
        n = new_expr(p, EXPR_LIT);
        if (n) n->value = v;
        return n;
    }

    if (t->code == '(') {
        advance(p);
        n = parse_expr(p);
        if (!n) return NULL;
        if (!expect(p, ')', "se esperaba ')'")) return NULL;
        return n;
    }

    if (t->code == KW_IDX || t->code == KW_PROGRESS) {
        ExprOp op = (t->code == KW_IDX) ? EXPR_IDX : EXPR_PROGRESS;
        advance(p);
        if (!expect(p, '(', "se esperaba '('")) return NULL;
        if (!expect(p, ')', "se esperaba ')'")) return NULL;
        return new_expr(p, op);
    }

    if (t->code == KW_SIN || t->code == KW_COS || t->code == KW_SQRT) {
        ExprOp op = EXPR_SQRT;
        if (t->code == KW_SIN) op = EXPR_SIN;
        else if (t->code == KW_COS) op = EXPR_COS;
        advance(p);
        if (!expect(p, '(', "se esperaba '('")) return NULL;
        Node *arg = parse_expr(p);
        if (!arg) return NULL;
        if (!expect(p, ')', "se esperaba ')'")) return NULL;
        n = new_expr(p, op);
        if (n) ast_append_child(n, arg);
        return n;
    }

    if (t->code == KW_POW) {
        advance(p);
        if (!expect(p, '(', "se esperaba '('")) return NULL;
        Node *a = parse_expr(p);
        if (!a) return NULL;
        if (!expect(p, ',', "se esperaba ','")) return NULL;
        Node *b = parse_expr(p);
        if (!b) return NULL;
        if (!expect(p, ')', "se esperaba ')'")) return NULL;
        return new_binary(p, EXPR_POW, a, b);
    }

    if (is_name(t)) {
        uint16_t id = strtab_add(t->start, t->len);
        if (id == STRTAB_INVALID) {
            fail(p, "nombre inválido o tabla de cadenas llena");
            return NULL;
        }
        advance(p);
        n = new_expr(p, EXPR_NAME);
        if (n) n->name_id = id;
        return n;
    }

    fail(p, "operando esperado");
    return NULL;
}

static Node *parse_unary(PState *p) {
    if (!p->failed && peek(p)->code == '-') {
        advance(p);
        Node *operand = parse_unary(p);
        if (!operand) return NULL;
        Node *n = new_expr(p, EXPR_NEG);
        if (n) ast_append_child(n, operand);
        return n;
    }
    return parse_primary(p);
}

static Node *parse_term(PState *p) {
    Node *left = parse_unary(p);
    while (left) {
        uint8_t c = peek(p)->code;
        ExprOp op = EXPR_MUL;
        if (c == '*')      op = EXPR_MUL;
        else if (c == '/') op = EXPR_DIV;
        else break;
        advance(p);
        Node *right = parse_unary(p);
        if (!right) return NULL;
        left = new_binary(p, op, left, right);
    }
    return left;
}

static Node *parse_expr(PState *p) {
    Node *left = parse_term(p);
    while (left) {
        uint8_t c = peek(p)->code;
        ExprOp op = EXPR_ADD;
        if (c == '+')      op = EXPR_ADD;
        else if (c == '-') op = EXPR_SUB;
        else break;
        advance(p);
        Node *right = parse_term(p);
        if (!right) return NULL;
        left = new_binary(p, op, left, right);
    }
    return left;
}

// ---------- reglas ----------
// regla [tipo] nombre : (#color | medida | número | cal(expr)) ;

static Node *parse_rule(PState *p) {
    advance(p);                                   // 'regla'
    const Token *t = peek(p);
    uint8_t explicit_type = 0;

    if (is_type_kw(t->code) && peek_next(p)->code != ':') {
        explicit_type = type_to_variant(t->code);
        advance(p);
        t = peek(p);
    }

    if (!is_name(t) && !is_type_kw(t->code)) {
        fail(p, "nombre de regla esperado");
        return NULL;
    }
    uint16_t name = strtab_add(t->start, t->len);
    if (name == STRTAB_INVALID) {
        fail(p, "nombre inválido o tabla de cadenas llena");
        return NULL;
    }
    advance(p);

    if (!expect(p, ':', "se esperaba ':'")) return NULL;

    Node *rule = new_node(p, AST_RULE);
    if (!rule) return NULL;
    rule->name_id = name;

    int neg = 0;
    if (peek(p)->code == '-') {
        neg = 1;
        advance(p);
    }
    t = peek(p);

    if (!neg && t->code == TOKEN_COLOR) {
        if (explicit_type && explicit_type != RULE_COLOR) {
            fail(p, "el tipo indicado no admite un color");
            return NULL;
        }
        rule->variant = RULE_COLOR;
        rule->value   = color_value(t);
        advance(p);
    } else if (!neg && t->code == KW_CAL) {
        advance(p);
        if (!expect(p, '(', "se esperaba '(' después de cal")) return NULL;
        Node *e = parse_expr(p);
        if (!e) return NULL;
        if (!expect(p, ')', "se esperaba ')' al cerrar cal")) return NULL;
        ast_append_child(rule, e);
        rule->variant = explicit_type ? explicit_type : (uint8_t)RULE_NUMBER;
    } else if (is_measure(p)) {
        uint8_t var = 0;
        uint32_t v = 0;
        if (!parse_measure(p, neg, &var, &v)) return NULL;
        if (explicit_type && explicit_type != var) {
            fail(p, "la unidad no coincide con el tipo indicado");
            return NULL;
        }
        rule->variant = var;
        rule->value   = v;
    } else if (neg) {
        fail(p, "se esperaba una medida tras '-'");
        return NULL;
    } else if (is_digits(t)) {
        uint32_t v = number_value(p, t);
        if (p->failed) return NULL;
        advance(p);
        rule->value   = v;
        rule->variant = explicit_type ? explicit_type : (uint8_t)RULE_NUMBER;
    } else {
        fail(p, "valor de regla esperado (#color, medida, número o cal(...))");
        return NULL;
    }

    if (!expect(p, ';', "se esperaba ';'")) return NULL;
    return rule;
}

// ---------- capas y bucles ----------

static Node *parse_statement(PState *p);
static Node *parse_items(PState *p, Node *owner, uint8_t stop);

static Node *parse_layer(PState *p) {
    advance(p);
    const Token *t = peek(p);
    if (!is_name(t)) {
        fail(p, "nombre de capa esperado");
        return NULL;
    }
    uint16_t name = strtab_add(t->start, t->len);
    if (name == STRTAB_INVALID) {
        fail(p, "nombre inválido o tabla de cadenas llena");
        return NULL;
    }
    advance(p);

    Node *layer = new_node(p, AST_LAYER);
    if (!layer) return NULL;
    layer->name_id = name;

    if (!expect(p, '{', "se esperaba '{'")) return NULL;
    if (!parse_items(p, layer, '}')) return NULL;
    if (!expect(p, '}', "se esperaba '}'")) return NULL;
    return layer;
}

static Node *parse_loop(PState *p) {
    advance(p);
    const Token *t = peek(p);
    if (!is_digits(t)) {
        fail(p, "número de iteraciones esperado");
        return NULL;
    }
    uint32_t count = number_value(p, t);
    if (p->failed) return NULL;
    if (count == 0) {
        fail(p, "el bucle necesita al menos una iteración");
        return NULL;
    }
    advance(p);

    Node *loop = new_node(p, AST_LOOP);
    if (!loop) return NULL;
    loop->value = count;

    if (!expect(p, '{', "se esperaba '{'")) return NULL;
    if (!parse_items(p, loop, '}')) return NULL;
    if (!expect(p, '}', "se esperaba '}'")) return NULL;
    return loop;
}

static Node *parse_statement(PState *p) {
    switch (peek(p)->code) {
        case KW_LAYER:
            return parse_layer(p);
        case KW_RULE:
            return parse_rule(p);
        case KW_LOOP:
            return parse_loop(p);
        case KW_ENDLAYER:
            fail(p, "'endlayer' no se usa: delimita la capa con { }");
            return NULL;
        default:
            fail(p, "instrucción inesperada (se esperaba capa, regla o bucle)");
            return NULL;
    }
}

static Node *parse_items(PState *p, Node *owner, uint8_t stop) {
    while (!p->failed && peek(p)->code != stop && peek(p)->code != TOKEN_EOF) {
        Node *s = parse_statement(p);
        if (!s) return NULL;
        ast_append_child(owner, s);
    }
    return p->failed ? NULL : owner;
}

// ---------- entrada pública ----------

Node *parser_parse(const Token *tokens, uint16_t count) {
    if (!tokens || count == 0) return NULL;

    ast_init();
    strtab_init();

    PState p = { tokens, count, 0, 0 };
    Node *root = new_node(&p, AST_LAYER);
    if (!root) return NULL;
    root->name_id = strtab_add("root", 4);

    if (!parse_items(&p, root, TOKEN_EOF)) return NULL;
    return root;
}
