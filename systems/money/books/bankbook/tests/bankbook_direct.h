#ifndef SYSTEMS_MONEY_BOOKS_BANKBOOK_TESTS_BANKBOOK_DIRECT_H
#define SYSTEMS_MONEY_BOOKS_BANKBOOK_TESTS_BANKBOOK_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/bankbook/tests/bankbook_bench.h"

typedef struct direct_sink {
    uint32_t reserves;
    uint32_t commits;
    bench_record record[BENCH_RECORDS];
} direct_sink;

void bankbook_direct_reset(void);
bankbook_book *bankbook_direct_book(void);
void bankbook_direct_handle(const bench_record *request, int64_t time_us, direct_sink *sink);
void direct_handle_blind(const bench_record *request, direct_sink *sink);
bool bankbook_direct_fold(const bench_record *record, int64_t time_us);

#endif
