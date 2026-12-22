// ast.c
// Pool estático de nodos: sin malloc, sin heap.
#include "ast.h"
#include "parser.h"
#include "string_table.h"
#include <stdio.h>
#include <string.h>

static Node    ast_pool[AST_POOL_MAX];
static uint16_t ast_pool_next = 0;

void ast_init(void) {
    memset(ast_pool, 0, sizeof(ast_pool));
    ast_pool_next = 0;
}

Node *ast_alloc(uint8_t type) {
    if (ast_pool_next >= AST_POOL_MAX) return NULL;
    Node *n = &ast_pool[ast_pool_next++];
    n->type    = type;
    n->variant = 0;
    n->name_id = STRTAB_INVALID;
    n->value   = 0;
    n->child   = NULL;
    n->next    = NULL;
    return n;
}

void ast_free_all(void) {
    ast_pool_next = 0;
}

void ast_append_child(Node *parent, Node *child) {
    if (!parent || !child) return;
    if (!parent->child) {
        parent->child = child;
        return;
    }
    Node *last = parent->child;
    while (last->next) last = last->next;
    last->next = child;
}

void ast_append_sibling(Node *node, Node *sibling) {
    if (!node || !sibling) return;
    while (node->next) node = node->next;
    node->next = sibling;
}

static const char *type_name(uint8_t t) {
    switch (t) {
        case AST_LAYER:   return "LAYER";
        case AST_RULE:    return "RULE";
        case AST_LOOP:    return "LOOP";
        case AST_EXPR:    return "EXPR";
        case AST_LITERAL: return "LITERAL";
        case AST_IDENT:   return "IDENT";
        default:          return "UNKNOWN";
    }
}

static const char *rule_variant_name(uint8_t v) {
    switch (v) {
        case RULE_COLOR:   return "color";
        case RULE_LENGTH:  return "length";
        case RULE_ANGLE:   return "angle";
        case RULE_PERCENT: return "percent";
        case RULE_TIME:    return "time";
        case RULE_NUMBER:  return "number";
        default:           return "?";
    }
}

static const char *expr_op_name(uint8_t op) {
    switch (op) {
        case EXPR_LIT:      return "lit";
        case EXPR_NAME:     return "name";
        case EXPR_IDX:      return "idx";
        case EXPR_PROGRESS: return "progress";
        case EXPR_NEG:      return "neg";
        case EXPR_ADD:      return "add";
        case EXPR_SUB:      return "sub";
        case EXPR_MUL:      return "mul";
        case EXPR_DIV:      return "div";
        case EXPR_SIN:      return "sin";
        case EXPR_COS:      return "cos";
        case EXPR_SQRT:     return "sqrt";
        case EXPR_POW:      return "pow";
        default:            return "?";
    }
}

void ast_print(const Node *node, int indent) {
    for (; node; node = node->next) {
        for (int i = 0; i < indent; i++) printf("  ");
        printf("%s", type_name(node->type));

        const char *name = strtab_get(node->name_id);
        if (name) printf(" \"%s\"", name);

        if (node->type == AST_EXPR) {
            printf(" <%s>", expr_op_name(node->variant));
        } else if (node->variant && node->type == AST_RULE) {
            printf(" [%s]", rule_variant_name(node->variant));
        }

        if (node->value) printf(" = %u", node->value & 0xFFFFFF);
        printf("\n");

        if (node->child) ast_print(node->child, indent + 1);
    }
}
