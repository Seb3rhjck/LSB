// unroll.c
// Desenrolla bucles. Cada copia de un bucle recibe su propio contexto (idx, count),
// y las reglas cal(...) se evalúan con ese contexto. La primera copia conserva el
// nombre de capa; las siguientes llevan sufijo _i (item, item_1, item_2).
#include "unroll.h"
#include "eval.h"
#include "string_table.h"
#include <stdio.h>
#include <string.h>

typedef struct {
    Node *head;
    Node *tail;
} List;

static int fail_unroll(const char *msg) {
    fprintf(stderr, "Error en desenrollado: %s\n", msg);
    return 0;
}

static void list_push(List *l, Node *n) {
    n->next = NULL;
    if (!l->head) {
        l->head = l->tail = n;
    } else {
        l->tail->next = n;
        l->tail = n;
    }
}

static int rename_with_suffix(Node *n, uint16_t base_id, uint32_t suffix) {
    const char *base = strtab_get(base_id);
    char buf[64];
    int len = snprintf(buf, sizeof buf, "%s_%lu",
                       base ? base : "anon", (unsigned long)suffix);
    if (len <= 0 || (size_t)len >= sizeof buf || len > 63)
        return fail_unroll("nombre de capa demasiado largo");
    uint16_t id = strtab_add(buf, (uint8_t)len);
    if (id == STRTAB_INVALID) return fail_unroll("tabla de cadenas llena");
    n->name_id = id;
    return 1;
}

static int unroll_node(const Node *src, EvalCtx c, uint32_t suffix, List *out);

static int unroll_list(const Node *first, EvalCtx c, List *out) {
    for (const Node *n = first; n; n = n->next) {
        if (!unroll_node(n, c, 0, out)) return 0;
    }
    return 1;
}

static int unroll_node(const Node *src, EvalCtx c, uint32_t suffix, List *out) {
    switch (src->type) {
    case AST_LAYER: {
        Node *n = ast_alloc(AST_LAYER);
        if (!n) return fail_unroll("pool de nodos lleno");
        n->name_id = src->name_id;
        if (suffix > 0 && !rename_with_suffix(n, src->name_id, suffix)) return 0;

        List kids = { NULL, NULL };
        if (!unroll_list(src->child, c, &kids)) return 0;
        n->child = kids.head;
        list_push(out, n);
        return 1;
    }

    case AST_RULE: {
        Node *n = ast_alloc(AST_RULE);
        if (!n) return fail_unroll("pool de nodos lleno");
        n->name_id = src->name_id;
        n->variant = src->variant;
        n->value   = src->value;
        if (src->child && !eval_expr(src->child, c, &n->value)) return 0;
        list_push(out, n);
        return 1;
    }

    case AST_LOOP: {
        uint32_t count = src->value;
        if (count == 0 || count > UNROLL_MAX_ITER)
            return fail_unroll("número de iteraciones fuera de rango");
        for (uint32_t i = 0; i < count; i++) {
            EvalCtx ci = { i, count };
            for (const Node *k = src->child; k; k = k->next) {
                if (!unroll_node(k, ci, i, out)) return 0;
            }
        }
        return 1;
    }

    case AST_EXPR:
        return fail_unroll("expresión fuera de una regla");

    default:
        return fail_unroll("tipo de nodo no soportado");
    }
}

Node *unroll_transform(const Node *root) {
    if (!root || root->type != AST_LAYER) {
        fail_unroll("raíz inválida");
        return NULL;
    }

    Node *r = ast_alloc(AST_LAYER);
    if (!r) {
        fail_unroll("pool de nodos lleno");
        return NULL;
    }
    r->name_id = root->name_id;

    List kids = { NULL, NULL };
    EvalCtx top = { 0, 1 };
    if (!unroll_list(root->child, top, &kids)) return NULL;

    r->child = kids.head;
    return r;
}
