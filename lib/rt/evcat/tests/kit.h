#ifndef LIB_RT_EVCAT_TESTS_KIT_H
#define LIB_RT_EVCAT_TESTS_KIT_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evdecl/evdecl.h"

enum { KIT_FIELDS = EV_MAX_FIELDS + 1, KIT_ENTRIES = EV_MAX_ENTRIES + 1, KIT_LIBRARIES = EV_MAX_LIBRARIES + 1 };

enum { KIT_SLOTS = 4 };

typedef struct kit_entry {
    ev_entry entry;
    ev_field fields[KIT_FIELDS];
    ev_field tail_fields[KIT_FIELDS];
} kit_entry;

typedef struct kit_catalog {
    ev_catalog catalog;
    const ev_entry *entries[KIT_ENTRIES];
    const ev_catalog *libraries[KIT_LIBRARIES];
} kit_catalog;

kit_entry *kit_entry_copy(uint32_t slot, const ev_entry *source);
kit_catalog *kit_catalog_copy(uint32_t slot, const ev_catalog *source);
kit_catalog *kit_catalog_of(const char *name, uint16_t scope, const ev_entry *entry);
const ev_entry *kit_wrap_parts_entry(void);
const ev_entry *kit_wrap_records_entry(void);
const ev_entry *kit_wide_entry(void);
const uint8_t *evcat_kit_text(const char *text);
size_t kit_len(const char *text);

#endif
