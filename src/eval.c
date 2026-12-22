// eval.c
// Evaluación de expresiones AST en compilación, con aritmética entera de 64 bits.
// Convenciones provisionales (la especificación aún no las fija):
//   progress() = idx * 1000 / count, en 0..999
//   sin(x), cos(x): x en grados enteros; resultado * 1000, redondeado
//   sqrt(x): parte entera de la raíz, x >= 0
//   pow(a, b): b >= 0
// El resultado final debe caber en uint24 (0..0xFFFFFF).
#include "eval.h"
#include "parser.h"
#include <math.h>
#include <stdio.h>

#define EVAL_MAX_OUT       ((int64_t)0xFFFFFF)
#define EVAL_OPERAND_LIMIT ((int64_t)1 << 31)
#define EVAL_PI            3.14159265358979323846

static int fail_eval(const char *msg) {
    fprintf(stderr, "Error en expresión: %s\n", msg);
    return 0;
}

static const Node *nth_child(const Node *e, int i) {
    const Node *c = e->child;
    while (c && i-- > 0) c = c->next;
    return c;
}

static int eval_rec(const Node *e, EvalCtx c, int64_t *out);

static int eval_arg(const Node *e, int i, EvalCtx c, int64_t *v) {
    const Node *a = nth_child(e, i);
    if (!a) return fail_eval("operando ausente");
    return eval_rec(a, c, v);
}

static int binary_op(uint8_t op, int64_t a, int64_t b, int64_t *out) {
    if (a > EVAL_OPERAND_LIMIT || a < -EVAL_OPERAND_LIMIT ||
        b > EVAL_OPERAND_LIMIT || b < -EVAL_OPERAND_LIMIT)
        return fail_eval("operando fuera de rango");

    switch (op) {
    case EXPR_ADD: *out = a + b; return 1;
    case EXPR_SUB: *out = a - b; return 1;
    case EXPR_MUL: *out = a * b; return 1;
    case EXPR_DIV:
        if (b == 0) return fail_eval("división entre cero");
        *out = a / b;
        return 1;
    case EXPR_POW:
        if (b < 0) return fail_eval("pow con exponente negativo");
        if (a == 0) { *out = (b == 0) ? 1 : 0; return 1; }
        if (a == 1) { *out = 1; return 1; }
        if (a == -1) { *out = (b % 2 == 0) ? 1 : -1; return 1; }
        if (b > 62) return fail_eval("pow demasiado grande");
        {
            int64_t r = 1;
            for (int64_t i = 0; i < b; i++) {
                r *= a;
                if (r > EVAL_OPERAND_LIMIT || r < -EVAL_OPERAND_LIMIT)
                    return fail_eval("desbordamiento en pow");
            }
            *out = r;
        }
        return 1;
    default:
        return fail_eval("operación binaria desconocida");
    }
}

static int unary_fn(uint8_t fn, int64_t a, int64_t *out) {
    switch (fn) {
    case EXPR_SIN:
    case EXPR_COS: {
        double rad = (double)a * EVAL_PI / 180.0;
        double r = (fn == EXPR_SIN) ? sin(rad) : cos(rad);
        *out = (int64_t)lround(r * 1000.0);
        return 1;
    }
    case EXPR_SQRT: {
        if (a < 0) return fail_eval("sqrt de número negativo");
        int64_t r = (int64_t)sqrt((double)a);
        while (r * r > a) r--;
        while ((r + 1) * (r + 1) <= a) r++;
        *out = r;
        return 1;
    }
    default:
        return fail_eval("función desconocida");
    }
}

static int eval_rec(const Node *e, EvalCtx c, int64_t *out) {
    if (!e || e->type != AST_EXPR) return fail_eval("se esperaba una expresión");
    int64_t a = 0, b = 0;

    switch (e->variant) {
    case EXPR_LIT:
        *out = (int64_t)e->value;
        return 1;
    case EXPR_IDX:
        *out = (int64_t)c.idx;
        return 1;
    case EXPR_PROGRESS:
        *out = (c.count > 1) ? ((int64_t)c.idx * 1000) / (int64_t)c.count : 0;
        return 1;
    case EXPR_NAME:
        return fail_eval("variable sin declarar (R1: solo variables estáticas)");
    case EXPR_NEG:
        if (!eval_arg(e, 0, c, &a)) return 0;
        *out = -a;
        return 1;
    case EXPR_ADD:
    case EXPR_SUB:
    case EXPR_MUL:
    case EXPR_DIV:
    case EXPR_POW:
        if (!eval_arg(e, 0, c, &a) || !eval_arg(e, 1, c, &b)) return 0;
        return binary_op(e->variant, a, b, out);
    case EXPR_SIN:
    case EXPR_COS:
    case EXPR_SQRT:
        if (!eval_arg(e, 0, c, &a)) return 0;
        return unary_fn(e->variant, a, out);
    default:
        return fail_eval("operación desconocida");
    }
}

int eval_expr(const Node *e, EvalCtx c, uint32_t *out) {
    int64_t v = 0;
    if (!eval_rec(e, c, &v)) return 0;
    if (v < 0 || v > EVAL_MAX_OUT)
        return fail_eval("resultado fuera de uint24 (0..16777215)");
    *out = (uint32_t)v;
    return 1;
}
