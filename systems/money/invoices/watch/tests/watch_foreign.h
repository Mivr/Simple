#ifndef SYSTEMS_MONEY_INVOICES_WATCH_TESTS_WATCH_FOREIGN_H
#define SYSTEMS_MONEY_INVOICES_WATCH_TESTS_WATCH_FOREIGN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { WATCH_FOREIGN_BASE_CAP = 128 };

typedef struct watch_foreign {
    const ev_entry *entries[WATCH_FOREIGN_BASE_CAP + 5];
    ev_catalog catalog;
    uint16_t first;
} watch_foreign;

bool watch_foreign_open(watch_foreign *foreign, const ev_catalog *base);
uint16_t watch_foreign_kind(const watch_foreign *foreign, uint16_t bind);

#endif
