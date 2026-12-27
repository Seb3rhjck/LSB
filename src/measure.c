// measure.c
#include "measure.h"
#include <string.h>

#define LENGTH_MIN (-524288)
#define LENGTH_MAX (524287)
#define ANGLE_MOD  36000
#define PERCENT_MAX_RAW 16777215

static int eq(const char *u, size_t n, const char *s) {
    size_t m = strlen(s);
    return n == m && memcmp(u, s, n) == 0;
}

int measure_parse_decimal(const char *s, size_t n, int64_t *num, int64_t *scale) {
    int64_t v = 0, sc = 1;
    int seen_dot = 0, digits = 0, decs = 0;
    if (n == 0) return 0;
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        if (c == '.') {
            if (seen_dot) return 0;
            seen_dot = 1;
            continue;
        }
        if (c < '0' || c > '9') return 0;
        digits++;
        if (digits > 9) return 0;
        v = v * 10 + (c - '0');
        if (seen_dot) {
            decs++;
            if (decs > 4) return 0;
            sc *= 10;
        }
    }
    if (digits == 0) return 0;
    if (s[n - 1] == '.') return 0;
    *num = v;
    *scale = sc;
    return 1;
}

int measure_unit(const char *u, size_t n, int *is_angle, int *unit, int *em) {
    *is_angle = 0;
    *unit = MEASURE_PX;
    *em = 0;
    if (eq(u, n, "px")) return 1;
    if (eq(u, n, "vw")) { *unit = MEASURE_VW; return 1; }
    if (eq(u, n, "vh")) { *unit = MEASURE_VH; return 1; }
    if (eq(u, n, "em") || eq(u, n, "rem")) { *em = 1; return 1; }
    if (eq(u, n, "deg")) { *is_angle = 1; return 1; }
    return 0;
}

// value = ((v & 0xFFFFF) << 4) | unit, v signed 20-bit
int measure_encode_length(int64_t num, int64_t scale, int neg, int unit, int em,
                          uint32_t *out, const char **err) {
    int64_t px = em ? num * 16 : num;   // 1em = 1rem = 16px (REV3 R3)
    if (px % scale != 0) {
        *err = "la longitud debe ser entera al convertirse a px";
        return 0;
    }
    int64_t v = px / scale;
    if (neg) v = -v;
    if (v < LENGTH_MIN || v > LENGTH_MAX) {
        *err = "longitud fuera de rango (20 bits con signo)";
        return 0;
    }
    *out = (((uint32_t)v & 0xFFFFFu) << 4) | (uint32_t)unit;
    return 1;
}

// centigrados, redondeo al más cercano, módulo 360 grados
int measure_encode_angle(int64_t num, int64_t scale, int neg,
                         uint32_t *out, const char **err) {
    (void)err;
    int64_t c = (2 * num * 100 + scale) / (2 * scale);
    if (neg) c = -c;
    c %= ANGLE_MOD;
    if (c < 0) c += ANGLE_MOD;
    *out = (uint32_t)c;
    return 1;
}

// p = (num / scale) / 100; value = round(p * 16777215), rango 0..100%
int measure_encode_percent(int64_t num, int64_t scale, int neg,
                           uint32_t *out, const char **err) {
    if (neg && num != 0) {
        *err = "el porcentaje no puede ser negativo";
        return 0;
    }
    if (num > 100 * scale) {
        *err = "el porcentaje no puede ser mayor que 100%";
        return 0;
    }
    int64_t v = (2 * num * PERCENT_MAX_RAW + 100 * scale) / (2 * 100 * scale);
    *out = (uint32_t)v;
    return 1;
}
