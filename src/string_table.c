// string_table.c
// Tabla global de cadenas: deduplicada, solo-apéndice, IDs estables.
#include "string_table.h"
#include <string.h>

static struct {
    char     buffer[STRTAB_MAX_CHARS];
    uint16_t offsets[STRTAB_MAX_STRINGS];
    uint8_t  lens[STRTAB_MAX_STRINGS];
    uint16_t count;
    uint16_t pos;
} g_strtab;

void strtab_init(void) {
    memset(&g_strtab, 0, sizeof(g_strtab));
}

uint16_t strtab_find(const char *str, uint8_t len) {
    if (!str || len == 0) return STRTAB_INVALID;
    for (uint16_t i = 0; i < g_strtab.count; i++) {
        if (g_strtab.lens[i] == len &&
            memcmp(g_strtab.buffer + g_strtab.offsets[i], str, len) == 0) {
            return i;
        }
    }
    return STRTAB_INVALID;
}

uint16_t strtab_add(const char *str, uint8_t len) {
    if (!str || len == 0 || len > STRTAB_MAX_LEN) return STRTAB_INVALID;

    uint16_t found = strtab_find(str, len);
    if (found != STRTAB_INVALID) return found;

    if (g_strtab.count >= STRTAB_MAX_STRINGS) return STRTAB_INVALID;
    if ((uint32_t)g_strtab.pos + len + 1 > STRTAB_MAX_CHARS) return STRTAB_INVALID;

    uint16_t id = g_strtab.count++;
    g_strtab.offsets[id] = g_strtab.pos;
    g_strtab.lens[id]    = len;
    memcpy(g_strtab.buffer + g_strtab.pos, str, len);
    g_strtab.buffer[g_strtab.pos + len] = '\0';
    g_strtab.pos += (uint16_t)(len + 1);
    return id;
}

const char *strtab_get(uint16_t id) {
    if (id >= g_strtab.count) return NULL;
    return g_strtab.buffer + g_strtab.offsets[id];
}

void strtab_stats(uint16_t *out_count, uint16_t *out_chars) {
    if (out_count) *out_count = g_strtab.count;
    if (out_chars) *out_chars = g_strtab.pos;
}
