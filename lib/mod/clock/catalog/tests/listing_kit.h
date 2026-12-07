#ifndef LIB_MOD_CLOCK_CATALOG_TESTS_LISTING_KIT_H
#define LIB_MOD_CLOCK_CATALOG_TESTS_LISTING_KIT_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

typedef struct listing_text {
    const unsigned char *bytes;
    size_t length;
} listing_text;

const char *listing_kinds_moved(const ev_catalog *catalog, listing_text before);
const char *listing_lock_stale(const ev_catalog *catalog, listing_text lock, uint16_t wake_kind);

#endif
