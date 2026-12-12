#ifndef SYSTEMS_MONEY_BANK_PAYREQ_TESTS_PAYREQ_SALES_H
#define SYSTEMS_MONEY_BANK_PAYREQ_TESTS_PAYREQ_SALES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { PAYREQ_SALES_ENTRIES = 5, PAYREQ_SALES_BASE_CAP = 128 };

typedef struct payreq_sales_foreign {
    const ev_entry *entries[PAYREQ_SALES_BASE_CAP + PAYREQ_SALES_ENTRIES];
    ev_catalog catalog;
    uint16_t first;
} payreq_sales_foreign;

bool payreq_sales_foreign_open(payreq_sales_foreign *foreign, const ev_catalog *base);
uint16_t payreq_sales_kind(const payreq_sales_foreign *foreign, uint16_t bind);

#endif
