#ifndef SYSTEMS_MONEY_BOOKS_MONTHCHECK_TESTS_MONTHCHECK_FOREIGN_H
#define SYSTEMS_MONEY_BOOKS_MONTHCHECK_TESTS_MONTHCHECK_FOREIGN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/books/monthcheck/monthcheck.h"

enum { MONTHCHECK_FOREIGN_BASE_CAP = 128 };

typedef struct monthcheck_foreign {
    const ev_entry *entries[MONTHCHECK_FOREIGN_BASE_CAP + MONTHCHECK_BIND_COUNT];
    ev_catalog catalog;
    uint16_t first;
} monthcheck_foreign;

bool monthcheck_foreign_open(monthcheck_foreign *foreign, const ev_catalog *base);
uint16_t monthcheck_foreign_kind(const monthcheck_foreign *foreign, uint16_t bind);

#endif
