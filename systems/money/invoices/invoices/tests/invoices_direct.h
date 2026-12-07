#ifndef SYSTEMS_MONEY_INVOICES_INVOICES_TESTS_INVOICES_DIRECT_H
#define SYSTEMS_MONEY_INVOICES_INVOICES_TESTS_INVOICES_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/invoices/tests/invoices_bench.h"

typedef struct direct_sink {
    uint32_t reserves;
    uint32_t commits;
    bench_record record[BENCH_RECORDS];
} direct_sink;

void invoices_direct_reset(void);
money_invoices_slice *direct_invoices(void);
const money_invoices_slice *direct_invoices_view(void);
void direct_counters(uint32_t records, uint32_t ibans, uint32_t text_used);
money_ledger_shared_ledger *invoices_direct_ledger(void);
money_bank_bank *invoices_direct_bank(void);
money_ledger_shared_ledger *direct_ledger_entries(void);
money_bank_bank *direct_bank_requests(void);
void invoices_direct_handle(const bench_record *request, int64_t time_us, direct_sink *sink);
bool invoices_direct_fold(const bench_record *record, int64_t time_us);

#endif
