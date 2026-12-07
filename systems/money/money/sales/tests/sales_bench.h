#ifndef SYSTEMS_MONEY_MONEY_SALES_TESTS_SALES_BENCH_H
#define SYSTEMS_MONEY_MONEY_SALES_TESTS_SALES_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/money/sales/sales.h"

enum { BENCH_SYSTEM = 2, BENCH_NIGHT = 20792, BENCH_NEXT_NIGHT = 20793, BENCH_TIME_S = 1796000000 };

typedef struct bench_given {
    uint32_t receipt;
    int32_t night;
    uint8_t status;
    uint8_t kind;
    uint8_t reg;
} bench_given;

typedef struct bench_cents {
    int32_t cash;
    int32_t card;
    int32_t other;
    int32_t tip;
} bench_cents;

bool sales_bench_open(void);
evtest_kit *sales_bench_kit(void);
const money_sales_shared_sales *bench_part(void);
bool sales_bench_preset(const money_sales_shared_sales *part);
void sales_bench_refusing(bool value);

evtest_rc sales_bench_put(const money_sales_receipt *receipt);
evtest_rc sales_bench_put_at(const money_sales_receipt *receipt, int64_t time_us);
evtest_rc sales_bench_mark(int64_t up_to_utc);
evtest_rc bench_store_receipt(const money_sales_receipt *receipt);
evtest_rc bench_store_totals(int32_t night, int64_t bar, int64_t door);
evtest_rc bench_store_mark(int64_t up_to_utc);
bool bench_fill_nights(int32_t first, uint32_t count);

uint32_t sales_bench_count(void);
uint16_t sales_bench_kind(uint32_t index);
bool sales_bench_output(uint32_t index, void *bytes, uint32_t length);
money_sales_rejected bench_rejected_at(uint32_t index);
bool bench_refused_with(uint8_t reason);
bool bench_figures_at(uint32_t index, sales_figures *figures);
bool bench_figures_follow(uint32_t index, int32_t night);
uint32_t sales_bench_count_of(uint16_t kind);

int64_t bench_start(int32_t night);
money_sales_receipt sales_bench_receipt(const bench_given *given);
money_sales_receipt bench_sale(uint32_t receipt, int32_t night);
money_sales_receipt bench_in_state(uint32_t receipt, uint8_t status);
void sales_bench_amounts(money_sales_receipt *receipt, const bench_cents *cents);
money_sales_night_totals sales_bench_totals_of(int32_t night, int64_t bar, int64_t door);
bool bench_income_balances(const money_sales_shared_night *night);

#endif
