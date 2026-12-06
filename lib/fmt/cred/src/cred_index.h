#ifndef LIB_FMT_CRED_SRC_CRED_INDEX_H
#define LIB_FMT_CRED_SRC_CRED_INDEX_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"

enum { CRED_REGION_NONE = 0, CRED_REGION_MIXED, CRED_REGION_DIGITS, CRED_UNIT_MAX = 4 };

typedef struct cred_window {
    uint64_t mixed_key;
    uint64_t hex_key;
    uint64_t decimal_key;
    uint64_t key;
    uint8_t seen;
    uint8_t hexes;
    uint8_t digits;
    uint8_t region;
    uint8_t reserved[4];
} cred_window;

typedef struct cred_unit {
    unsigned char bytes[CRED_UNIT_MAX];
    uint8_t count;
    uint8_t reserved[3];
} cred_unit;

void cred_window_push(cred_window *window, unsigned char byte);
uint64_t cred_unit_read(core_str_t text, uint64_t offset, cred_unit *unit);
uint64_t cred_heap_sort(uint64_t *keys, uint64_t count);
uint64_t cred_keys_unique(uint64_t *keys, uint64_t count, uint64_t *compared);
bool cred_index_sound(const cred_index *table);
uint64_t cred_index_order(cred_index *table);
uint64_t cred_index_search(const cred_index *table, core_str_t text, bool *found);

#endif
