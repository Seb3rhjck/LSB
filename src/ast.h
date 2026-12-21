// ast.h
#pragma once
#include <stdint.h>

#define AST_POOL_MAX 4096

typedef enum {
    AST_LAYER   = 0x10,
    AST_RULE    = 0x20,
    AST_LOOP    = 0x30,
    AST_EXPR    = 0x40,
    AST_LITERAL = 0x50,
    AST_IDENT   = 0x60
} AST_Type;

typedef enum {
    RULE_COLOR   = 0x01,
    RULE_LENGTH  = 0x02,
    RULE_ANGLE   = 0x03,
    RULE_PERCENT = 0x04,
    RULE_TIME    = 0x05,
    RULE_NUMBER  = 0x06
} AST_Variant;

typedef struct Node {
    uint8_t      type;
    uint8_t      variant;
    uint16_t     name_id;
    uint32_t     value;
    struct Node *child;
    struct Node *next;
} Node;

void  ast_init(void);
Node *ast_alloc(uint8_t type);   // NULL si el pool está lleno
void  ast_free_all(void);        // reinicia el pool (un archivo por ejecución)
void  ast_append_child(Node *parent, Node *child);
void  ast_append_sibling(Node *node, Node *sibling);
void  ast_print(const Node *node, int indent);
