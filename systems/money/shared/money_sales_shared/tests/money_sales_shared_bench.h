#ifndef SYSTEMS_MONEY_SHARED_MONEY_SALES_SHARED_TESTS_MONEY_SALES_SHARED_BENCH_H
#define SYSTEMS_MONEY_SHARED_MONEY_SALES_SHARED_TESTS_MONEY_SALES_SHARED_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"

enum { BENCH_SYSTEM = 2, BENCH_NIGHT = 20792, BENCH_FIRST_NIGHT = 20000 };

typedef struct bench_given_receipt {
    uint32_t receipt;
    int32_t night;
    uint8_t status;
    uint8_t kind;
    uint8_t reg;
} bench_given_receipt;

typedef struct bench_cents {
    int32_t cash;
    int32_t card;
    int32_t other;
    int32_t tip;
} bench_cents;

bool sales_shared_bench_open(void);
evtest_kit *sales_shared_bench_kit(void);
const money_sales_shared_sales *bench_sales(void);
money_sales_shared_sales *bench_sales_to_change(void);
void sales_shared_bench_refusing(bool value);
bool sales_shared_bench_refold(void);
bool sales_shared_bench_preset(const money_sales_shared_sales *state);

evtest_rc sales_shared_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored);
void bench_direct_into(money_sales_shared_sales *state, uint16_t kind, const void *bytes, uint32_t length);
void sales_shared_bench_direct(uint16_t kind, const void *bytes, uint32_t length);
evtest_rc sales_shared_bench_step(uint16_t kind, const void *bytes, uint32_t length);
evtest_rc bench_put(const money_sales_receipt *receipt);
evtest_rc bench_put_step(const money_sales_receipt *receipt);
evtest_rc bench_totals(int32_t night, int64_t bar, int64_t door);
evtest_rc bench_dropped(int32_t night);
evtest_rc sales_shared_bench_mark(int64_t up_to_utc);
evtest_rc sales_shared_bench_rejected(uint32_t receipt, int32_t night, uint8_t reason);

int64_t sales_shared_bench_start(int32_t night);
money_sales_night_totals bench_totals_of(int32_t night, int64_t bar, int64_t door);
money_sales_receipt bench_receipt(const bench_given_receipt *given);
money_sales_receipt sales_shared_bench_sale(uint32_t receipt, int32_t night);
money_sales_receipt sales_shared_bench_sale_at(uint32_t receipt, int32_t night, uint8_t reg, int64_t after_start_s);
void bench_amounts(money_sales_receipt *receipt, const bench_cents *cents);
evtest_rc sales_shared_bench_fill_nights(int32_t first, uint32_t count);
evtest_rc bench_put_receipts(uint32_t first, uint32_t count);
evtest_rc bench_put_one_per_night(uint32_t count);
bool sales_shared_bench_income_balances(const money_sales_shared_night *night);

#endif
