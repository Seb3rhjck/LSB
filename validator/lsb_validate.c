// validator/lsb_validate.c
// Valida archivos .lsb según LSB REV3 (LSB-RE-20261223-0003-AST-SPEC).
// Independiente del compilador: solo lee bytes.
// Uso: lsb_validate archivo.lsb   ->  0 válido, 1 inválido, 2 uso o lectura.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HEADER_SIZE   6
#define NODE_SIZE     6
#define NAME_NONE     0xFFFFu
#define KIND_LAYER    0x1
#define KIND_RULE     0x2
#define KIND_END      0x3
#define VAR_COLOR     0x1
#define VAR_LENGTH    0x2
#define VAR_ANGLE     0x3
#define VAR_PERCENT   0x4
#define VAR_TIME      0x5
#define VAR_NUMBER    0x6
#define ANGLE_LIMIT   36000u
#define MAX_STRINGS   256u
#define MAX_FILE      (16u * 1024u * 1024u)

static uint8_t *buf = NULL;
static size_t   len = 0;

static int fail_at(size_t off, const char *msg) {
    fprintf(stderr, "INVALIDO en byte 0x%zx: %s\n", off, msg);
    return 0;
}

static uint16_t rd16(size_t off) {
    return (uint16_t)(buf[off] | ((unsigned)buf[off + 1] << 8));
}

static uint32_t rd24(size_t off) {
    return (uint32_t)buf[off] | ((uint32_t)buf[off + 1] << 8) |
           ((uint32_t)buf[off + 2] << 16);
}

static int load(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return 0; }
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 0; }
    long sz = ftell(f);
    rewind(f);
    if (sz < 0 || (unsigned long)sz > MAX_FILE) {
        fprintf(stderr, "tamaño no válido: %ld bytes\n", sz);
        fclose(f);
        return 0;
    }
    buf = malloc(sz > 0 ? (size_t)sz : 1);
    if (!buf) { fclose(f); return 0; }
    len = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    return len == (size_t)sz;
}

static int check_header(uint16_t *node_count) {
    if (len < HEADER_SIZE) return fail_at(len, "archivo más corto que la cabecera");
    if (buf[0] != 'L' || buf[1] != 'S' || buf[2] != 'B')
        return fail_at(0, "magia distinta de 'LSB'");
    if (buf[3] != 0x01) return fail_at(3, "versión no soportada (se espera 0x01)");
    *node_count = rd16(4);
    return 1;
}

static int check_strings(size_t data_start, uint16_t *nstr) {
    if (data_start + 2 > len) return fail_at(data_start, "falta la tabla de cadenas");
    uint16_t count = rd16(data_start);
    if (count > MAX_STRINGS) return fail_at(data_start, "más cadenas que el máximo (256)");
    size_t off_base  = data_start + 2;
    size_t data_base = off_base + 2u * count;
    if (data_base > len) return fail_at(off_base, "tabla de offsets fuera del archivo");
    if (count == 0 && data_base != len) return fail_at(data_base, "bytes sobrantes al final");

    size_t starts[MAX_STRINGS];
    size_t ends[MAX_STRINGS];
    for (uint16_t i = 0; i < count; i++) {
        size_t rel = rd16(off_base + 2u * i);
        if (i == 0 && rel != 0) return fail_at(off_base, "el primer offset debe ser 0");
        if (i > 0 && rel <= (size_t)rd16(off_base + 2u * (i - 1)))
            return fail_at(off_base + 2u * i, "offsets no crecientes");
        starts[i] = data_base + rel;
        if (starts[i] >= len) return fail_at(off_base + 2u * i, "offset fuera del archivo");
    }
    for (uint16_t i = 0; i < count; i++) {
        size_t end = (i + 1 < count) ? starts[i + 1] : len;
        if (end <= starts[i]) return fail_at(starts[i], "cadena vacía o sin terminador");
        if (buf[end - 1] != 0) return fail_at(end - 1, "cadena sin terminador nulo");
        for (size_t k = starts[i]; k + 1 < end; k++) {
            if (buf[k] == 0) return fail_at(k, "terminador nulo interno: cadena mal delimitada");
        }
        ends[i] = end;
    }
    for (uint16_t i = 0; i < count; i++) {
        for (uint16_t j = 0; j < i; j++) {
            size_t li = ends[i] - starts[i];
            size_t lj = ends[j] - starts[j];
            if (li == lj && memcmp(buf + starts[i], buf + starts[j], li) == 0)
                return fail_at(starts[i], "cadena duplicada en la tabla (viola R7)");
        }
    }
    *nstr = count;
    return 1;
}

static int check_nodes(uint16_t n, uint16_t nstr) {
    if (n == 0) return fail_at(4, "node_count = 0: falta la capa raíz");
    size_t   depth    = 0;
    uint16_t next_new = 0;

    for (uint32_t i = 0; i < n; i++) {
        size_t   off  = HEADER_SIZE + (size_t)i * NODE_SIZE;
        uint8_t  kind = buf[off] >> 4;
        uint8_t  var  = buf[off] & 0x0F;
        uint16_t name = rd16(off + 1);
        uint32_t val  = rd24(off + 3);

        if (i == 0 && kind != KIND_LAYER) return fail_at(off, "el primer nodo debe ser LAYER");

        switch (kind) {
        case KIND_LAYER:
            if (var != 0)          return fail_at(off, "LAYER con variante distinta de 0");
            if (name == NAME_NONE) return fail_at(off + 1, "LAYER sin nombre");
            depth++;
            break;
        case KIND_END:
            if (var != 0 || name != NAME_NONE || val != 0)
                return fail_at(off, "LAYER_END con campos distintos de cero");
            if (depth == 0) return fail_at(off, "LAYER_END sin capa abierta");
            depth--;
            break;
        case KIND_RULE:
            if (var == VAR_TIME)
                return fail_at(off, "tipo time no está definido en REV3");
            if (var < VAR_COLOR || var > VAR_NUMBER)
                return fail_at(off, "variante de regla reservada o desconocida");
            if (name == NAME_NONE) return fail_at(off + 1, "RULE sin nombre");
            if (var == VAR_ANGLE && val >= ANGLE_LIMIT)
                return fail_at(off + 3, "ángulo fuera de 0..35999 centigrados");
            if (var == VAR_LENGTH && (val & 0x0F) > 2)
                return fail_at(off + 3, "unidad de longitud desconocida");
            break;
        default:
            return fail_at(off, "tipo de nodo desconocido");
        }

        if (name != NAME_NONE) {
            if (name >= nstr)
                return fail_at(off + 1, "name_id fuera de la tabla de cadenas");
            if (name > next_new)
                return fail_at(off + 1, "cadenas no numeradas por orden de primera aparición");
            if (name == next_new) next_new++;
        }
        if (depth == 0 && i != (uint32_t)n - 1)
            return fail_at(off, "nodos después del cierre de la capa raíz");
    }
    if (depth != 0)
        return fail_at(HEADER_SIZE + (size_t)n * NODE_SIZE, "capas sin cerrar");
    if (next_new != nstr)
        return fail_at(4, "cadenas declaradas que ningún nodo usa");
    return 1;
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "uso: %s archivo.lsb\n", argv[0]);
        return 2;
    }
    if (!load(argv[1])) { free(buf); return 2; }

    int ok = 0;
    uint16_t n = 0, nstr = 0;
    if (check_header(&n)) {
        size_t data_start = HEADER_SIZE + (size_t)n * NODE_SIZE;
        if (data_start > len) {
            fail_at(len, "node_count declara más nodos de los que hay en el archivo");
        } else if (check_strings(data_start, &nstr) && check_nodes(n, nstr)) {
            ok = 1;
        }
    }
    if (ok) printf("VALIDO: %u nodos, %u cadenas, %zu bytes\n", n, nstr, len);
    free(buf);
    return ok ? 0 : 1;
}
