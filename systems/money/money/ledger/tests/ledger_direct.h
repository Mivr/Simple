#ifndef SYSTEMS_MONEY_MONEY_LEDGER_TESTS_LEDGER_DIRECT_H
#define SYSTEMS_MONEY_MONEY_LEDGER_TESTS_LEDGER_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/ledger/tests/ledger_bench.h"

typedef struct direct_sink {
    uint32_t reserves;
    uint32_t commits;
    bench_record record[BENCH_RECORDS];
} direct_sink;

void ledger_direct_reset(void);
money_ledger_shared_ledger *ledger_direct_ledger(void);
void ledger_direct_handle(const bench_record *request, int64_t time_us, direct_sink *sink);
bool ledger_direct_fold(const bench_record *record, int64_t time_us);

#endif
