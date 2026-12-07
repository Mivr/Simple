#ifndef LIB_MOD_PROBE_CATALOG_PROBE_CATALOG_H
#define LIB_MOD_PROBE_CATALOG_PROBE_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { PROBE_NAME_BYTES = 16, PROBE_RECORDS_MAX = 8 };

typedef struct probe_nested {
    struct {
        uint32_t scope;
        uint16_t kind;
        uint16_t reserved;
    } call;
    char name[PROBE_NAME_BYTES];
    uint32_t count;
    uint32_t reserved;
} probe_nested;

typedef struct probe_value {
    int64_t value;
} probe_value;

extern const ev_entry probe_nested_entry;
extern const ev_catalog probe_library;

#endif
