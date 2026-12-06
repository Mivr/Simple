#ifndef LIB_RT_EVCAT_EVCAT_H
#define LIB_RT_EVCAT_EVCAT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    EVCAT_HASH_BYTES = 32,
    EVCAT_LOCK_VERSION = 1,
    EVCAT_LOCK_LINE_BYTES = 160,
    EVCAT_NO_INDEX = 0xFFFF
};

typedef enum evcat_rc {
    EVCAT_OK = 0,
    EVCAT_ARG,
    EVCAT_CATALOG_NAME,
    EVCAT_SCOPE,
    EVCAT_TOO_MANY,
    EVCAT_ENTRY_NAME,
    EVCAT_ENTRY_TWICE,
    EVCAT_BORDER,
    EVCAT_FIELD_NAME,
    EVCAT_FIELD_TWICE,
    EVCAT_SCALAR,
    EVCAT_ALIGNMENT,
    EVCAT_PADDING,
    EVCAT_FIXED_TOO_LARGE,
    EVCAT_ROLE,
    EVCAT_RANGE,
    EVCAT_TAIL,
    EVCAT_TOO_LARGE,
    EVCAT_LIBRARY
} evcat_rc;

typedef struct evcat_report {
    evcat_rc result;
    uint16_t entry;
    uint16_t field;
    bool in_tail;
} evcat_report;

typedef enum evcat_validity {
    EVCAT_VALID = 0,
    EVCAT_SHORT,
    EVCAT_LONG,
    EVCAT_NOT_ZERO,
    EVCAT_TAIL_MISMATCH,
    EVCAT_OUT_OF_RANGE
} evcat_validity;

typedef enum evcat_lock_rc {
    EVCAT_LOCK_OK = 0,
    EVCAT_LOCK_ARG,
    EVCAT_LOCK_SYNTAX,
    EVCAT_LOCK_SCOPE,
    EVCAT_LOCK_ENTRY_CHANGED,
    EVCAT_LOCK_ENTRY_REMOVED,
    EVCAT_LOCK_ENTRY_REORDERED,
    EVCAT_LOCK_RANGE_CHANGED,
    EVCAT_LOCK_STALE
} evcat_lock_rc;

typedef struct evcat_lock_report {
    evcat_lock_rc result;
    uint32_t line;
    uint16_t entry;
    char expected[EVCAT_LOCK_LINE_BYTES];
} evcat_lock_report;

evcat_rc evcat_check(const ev_catalog *catalog, evcat_report *report);
evcat_rc evcat_entry_check(const ev_entry *entry, evcat_report *report);
const ev_entry *evcat_entry(const ev_catalog *catalog, uint16_t kind);
uint32_t evcat_payload_max(const ev_entry *entry);
size_t evcat_canonical(const ev_entry *entry, char *text, size_t cap);
bool evcat_entry_hash(const ev_entry *entry, uint8_t hash[EVCAT_HASH_BYTES]);
bool evcat_head(const ev_catalog *catalog, uint16_t length, uint8_t head[EVCAT_HASH_BYTES]);
evcat_lock_rc evcat_lock_check(const ev_catalog *catalog, const uint8_t *text, size_t text_bytes,
                               evcat_lock_report *report);
evcat_validity evcat_layout(const ev_entry *entry, const unsigned char *payload, uint32_t len);
evcat_validity evcat_values(const ev_entry *entry, const unsigned char *payload, uint32_t len);

#endif
