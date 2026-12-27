// measure.h
// Codificación de medidas según LSB REV3 §6. Aritmética entera, sin coma flotante.
#pragma once
#include <stddef.h>
#include <stdint.h>

#define MEASURE_PX 0
#define MEASURE_VW 1
#define MEASURE_VH 2

// Parsea "NN.NNNN" (solo dígitos y un punto, hasta 4 decimales) como num / scale.
int measure_parse_decimal(const char *s, size_t n, int64_t *num, int64_t *scale);

// Identifica una unidad. is_angle=1 para deg. em=1 para em y rem (16px).
int measure_unit(const char *u, size_t n, int *is_angle, int *unit, int *em);

int measure_encode_length(int64_t num, int64_t scale, int neg, int unit, int em,
                          uint32_t *out, const char **err);
int measure_encode_angle(int64_t num, int64_t scale, int neg,
                         uint32_t *out, const char **err);
int measure_encode_percent(int64_t num, int64_t scale, int neg,
                           uint32_t *out, const char **err);
