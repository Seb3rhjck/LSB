// emit.c
// Escritura del formato .lsb (REV3). Todo en little-endian.
//   Encabezado: 'L' 'S' 'B' 0x01 node_count(u16)
//   Nodos:      type_variant(u8) name_id(u16) value(u24), 6 bytes cada uno
//               LAYER_END (0x30) se escribe después de cada capa, con name_id 0xFFFF.
//   Cadenas:    count(u16) offset[count](u16) datos terminados en 0
// Los name_id son índices locales, numerados por orden de primera aparición.
#include "emit.h"
#include "string_table.h"
#include <string.h>

#define LSB_VERSION      0x01
#define LOCAL_MAX        256
#define LOCAL_NONE       0xFFFF
#define LAYER_END_BYTE   0x30

typedef struct {
    uint16_t global_id[LOCAL_MAX];
    uint16_t count;
} LocalTable;

static int local_register(LocalTable *lt, uint16_t global_id, uint16_t *out_local) {
    if (global_id == STRTAB_INVALID) { *out_local = LOCAL_NONE; return 1; }
    for (uint16_t i = 0; i < lt->count; i++) {
        if (lt->global_id[i] == global_id) { *out_local = i; return 1; }
    }
    if (lt->count >= LOCAL_MAX) return 0;
    lt->global_id[lt->count] = global_id;
    *out_local = lt->count++;
    return 1;
}

static int put_u8(FILE *f, uint8_t v) {
    return fputc(v, f) != EOF;
}

static int put_u16(FILE *f, uint16_t v) {
    uint8_t b[2] = { (uint8_t)(v & 0xFF), (uint8_t)((v >> 8) & 0xFF) };
    return fwrite(b, 1, 2, f) == 2;
}

static int put_u24(FILE *f, uint32_t v) {
    uint8_t b[3] = { (uint8_t)(v & 0xFF), (uint8_t)((v >> 8) & 0xFF),
                     (uint8_t)((v >> 16) & 0xFF) };
    return fwrite(b, 1, 3, f) == 3;
}

// Tipo en los 4 bits altos, variante en los bajos
static uint8_t type_variant(const Node *n) {
    uint8_t type_hi = (uint8_t)(n->type & 0xF0);
    uint8_t var_lo  = (uint8_t)(n->variant & 0x0F);
    return (uint8_t)(type_hi | var_lo);
}

// Cuenta nodos emitidos: cada capa suma un LAYER_END adicional
static int count_nodes(const Node *n, uint32_t *total) {
    for (; n; n = n->next) {
        (*total)++;
        if (!count_nodes(n->child, total)) return 0;
        if (n->type == AST_LAYER) (*total)++;
    }
    return 1;
}

static int write_nodes(const Node *n, FILE *out, LocalTable *lt) {
    for (; n; n = n->next) {
        uint16_t local;
        if (!local_register(lt, n->name_id, &local)) {
            fprintf(stderr, "Error en emit: más de %d cadenas distintas\n", LOCAL_MAX);
            return 0;
        }
        if (!put_u8(out, type_variant(n)))      return 0;
        if (!put_u16(out, local))               return 0;
        if (!put_u24(out, n->value & 0xFFFFFF)) return 0;

        if (!write_nodes(n->child, out, lt)) return 0;

        if (n->type == AST_LAYER) {
            if (!put_u8(out, LAYER_END_BYTE))   return 0;
            if (!put_u16(out, LOCAL_NONE))      return 0;
            if (!put_u24(out, 0))               return 0;
        }
    }
    return 1;
}

static int write_strings(FILE *out, const LocalTable *lt) {
    if (!put_u16(out, lt->count)) return 0;

    uint16_t offset = 0;
    for (uint16_t i = 0; i < lt->count; i++) {
        if (!put_u16(out, offset)) return 0;
        const char *s = strtab_get(lt->global_id[i]);
        if (!s) return 0;
        offset = (uint16_t)(offset + strlen(s) + 1);
    }
    for (uint16_t i = 0; i < lt->count; i++) {
        const char *s = strtab_get(lt->global_id[i]);
        size_t n = strlen(s) + 1;
        if (fwrite(s, 1, n, out) != n) return 0;
    }
    return 1;
}

int emit_write(const Node *root, FILE *out) {
    if (!root || !out) return 0;

    uint32_t total = 0;
    if (!count_nodes(root, &total)) return 0;
    if (total > 0xFFFF) {
        fprintf(stderr, "Error en emit: demasiados nodos (%u)\n", total);
        return 0;
    }

    if (fwrite("LSB", 1, 3, out) != 3)            return 0;
    if (!put_u8(out, LSB_VERSION))                 return 0;
    if (!put_u16(out, (uint16_t)total))            return 0;

    LocalTable lt;
    memset(&lt, 0, sizeof lt);
    FILE *body = tmpfile();
    if (!body) { perror("tmpfile"); return 0; }

    if (!write_nodes(root, body, &lt)) { fclose(body); return 0; }
    if (!write_strings(body, &lt))     { fclose(body); return 0; }

    rewind(body);
    char buf[4096];
    size_t got;
    while ((got = fread(buf, 1, sizeof buf, body)) > 0) {
        if (fwrite(buf, 1, got, out) != got) { fclose(body); return 0; }
    }
    fclose(body);
    return 1;
}
