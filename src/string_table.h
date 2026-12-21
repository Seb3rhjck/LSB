// string_table.h
#pragma once
#include <stdint.h>

#define STRTAB_MAX_STRINGS 256
#define STRTAB_MAX_CHARS   4096
#define STRTAB_MAX_LEN     63
#define STRTAB_INVALID     0xFFFF

void        strtab_init(void);
uint16_t    strtab_add(const char *str, uint8_t len);
const char *strtab_get(uint16_t id);
uint16_t    strtab_find(const char *str, uint8_t len);
void        strtab_stats(uint16_t *out_count, uint16_t *out_chars);
