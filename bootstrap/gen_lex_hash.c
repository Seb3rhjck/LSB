// gen_lex_hash.c
// Genera src/lexer_hash.h: tabla ordenada y sin duplicados de lexemas tri-idioma.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

typedef struct {
    const char *lex[3];   // [en, es, zh]
    uint8_t code;
} Triplet;

static const Triplet TRIP[] = {
    {{"layer",    "capa",      "层"},      0x10},
    {{"endlayer", "fincapa",   "终层"},    0x11},
    {{"rule",     "regla",     "规"},      0x20},
    {{"color",    "color",     "色"},      0x21},
    {{"length",   "longitud",  "长"},      0x22},
    {{"angle",    "angulo",    "角"},      0x23},
    {{"percent",  "porcentaje","百分比"},  0x24},
    {{"time",     "tiempo",    "时"},      0x25},
    {{"number",   "numero",    "数"},      0x26},
    {{"loop",     "bucle",     "循环"},    0x30},
    {{"endloop",  "finbucle",  "终循环"},  0x31},
    {{"animate",  "animar",    "动画"},    0x32},
    {{"key",      "clave",     "关键"},    0x33},
    {{"if",       "si",        "如果"},    0x40},
    {{"else",     "sino",      "否则"},    0x41},
    {{"import",   "importar",  "导入"},    0x50},
    {{"export",   "exportar",  "导出"},    0x51},
    {{"cal",      "cal",       "算"},      0xE0},
    {{"idx",      "idx",       "序"},      0xE1},
    {{"progress", "progreso",  "进"},      0xE2},
    {{"sin",      "sin",       "正弦"},    0xE3},
    {{"cos",      "cos",       "余弦"},    0xE4},
    {{"pow",      "pot",       "幂"},      0xE5},
    {{"sqrt",     "raiz",      "根"},      0xE6},
    {{"true",     "verdadero", "真"},      0xF0},
    {{"false",    "falso",     "假"},      0xF1},
};
#define TRIP_COUNT (sizeof(TRIP) / sizeof(TRIP[0]))

typedef struct {
    char *str;
    uint8_t code;
} Entry;

// Sustituto de strdup (POSIX): usa solo C99
static char *dup_str(const char *s) {
    size_t n = strlen(s) + 1;
    char *p = malloc(n);
    if (p) memcpy(p, s, n);
    return p;
}

static int cmp_entry(const void *a, const void *b) {
    const Entry *x = a, *y = b;
    return strcmp(x->str, y->str);
}

static int validate_triplets(void) {
    for (size_t t = 0; t < TRIP_COUNT; ++t) {
        for (int i = 0; i < 3; ++i) {
            const char *s = TRIP[t].lex[i];
            if (!s || s[0] == '\0') {
                fprintf(stderr, "[ERROR] lexema vacío o NULL (código 0x%02X, idioma %d)\n",
                        TRIP[t].code, i);
                return 0;
            }
            if (strlen(s) > 255) {
                fprintf(stderr, "[ERROR] lexema excede 255 bytes: \"%s\"\n", s);
                return 0;
            }
        }
    }
    return 1;
}

static void escape_cstr(FILE *f, const char *s) {
    for (; *s; ++s) {
        switch (*s) {
            case '\\': fputs("\\\\", f); break;
            case '"':  fputs("\\\"", f); break;
            default:   fputc(*s, f);     break;
        }
    }
}

int main(void) {
    if (!validate_triplets()) return 1;

    size_t cap = TRIP_COUNT * 3;
    Entry *all = malloc(cap * sizeof *all);
    if (!all) { fprintf(stderr, "[ERROR] sin memoria\n"); return 1; }

    size_t n = 0;
    for (size_t t = 0; t < TRIP_COUNT; ++t) {
        for (int i = 0; i < 3; ++i) {
            all[n].str = dup_str(TRIP[t].lex[i]);
            if (!all[n].str) { fprintf(stderr, "[ERROR] sin memoria\n"); return 1; }
            all[n].code = TRIP[t].code;
            n++;
        }
    }

    qsort(all, n, sizeof *all, cmp_entry);

    // Eliminar duplicados idénticos; rechazar lexemas ambiguos
    Entry *uniq = malloc(n * sizeof *uniq);
    if (!uniq) { fprintf(stderr, "[ERROR] sin memoria\n"); return 1; }
    size_t m = 0;
    for (size_t i = 0; i < n; ++i) {
        if (m > 0 && strcmp(uniq[m - 1].str, all[i].str) == 0) {
            if (uniq[m - 1].code != all[i].code) {
                fprintf(stderr, "[ERROR] lexema \"%s\" asignado a dos códigos (0x%02X y 0x%02X)\n",
                        all[i].str, uniq[m - 1].code, all[i].code);
                return 1;
            }
            free(all[i].str);
        } else {
            uniq[m++] = all[i];
        }
    }
    free(all);

    FILE *h = fopen("lexer_hash.h", "w");
    if (!h) { perror("lexer_hash.h"); return 1; }

    fprintf(h,
        "#pragma once\n"
        "#include <stdint.h>\n"
        "\n"
        "// GENERADO por bootstrap/gen_lex_hash.c. No editar a mano.\n"
        "// Tabla ordenada (strcmp / bytes sin signo) para búsqueda binaria.\n"
        "typedef struct { const char *lex; uint8_t len; uint8_t code; } LexEnt;\n"
        "static const LexEnt LEX_MAP[] = {\n");

    for (size_t i = 0; i < m; ++i) {
        fputs("    {\"", h);
        escape_cstr(h, uniq[i].str);
        fprintf(h, "\", %zu, 0x%02X},\n", strlen(uniq[i].str), uniq[i].code);
        free(uniq[i].str);
    }
    free(uniq);

    fprintf(h,
        "    {NULL, 0, 0}\n"
        "};\n"
        "#define LEX_MAP_SIZE %zu  // excluye terminador NULL\n", m);

    if (fclose(h) != 0) { perror("lexer_hash.h"); return 1; }

    printf("lexer_hash.h generado (%zu tokens únicos, ordenados)\n", m);
    return 0;
}
