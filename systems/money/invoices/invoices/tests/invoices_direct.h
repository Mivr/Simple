#ifndef SYSTEMS_MONEY_INVOICES_INVOICES_TESTS_INVOICES_DIRECT_H
#define SYSTEMS_MONEY_INVOICES_INVOICES_TESTS_INVOICES_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/invoices/tests/invoices_bench.h"

typedef struct {
    uint32_t reserves;
    uint32_t commits;
    bench_record record[BENCH_RECORDS];
} direct_sink;

void direct_reset(void);
money_invoices_slice *direct_invoices(void);
money_ledger_shared_ledger *direct_ledger(void);
money_bank_bank *direct_bank(void);
void direct_handle(const bench_record *request, int64_t time_us, direct_sink *sink);
bool direct_fold(const bench_record *record, int64_t time_us);

#endif
