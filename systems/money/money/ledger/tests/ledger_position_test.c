#include "ctest/ctest.h"
#include "systems/money/money/ledger/tests/ledger_bench.h"

enum { NIGHT = BENCH_NIGHT };

static uint32_t add_flagged(uint8_t direction, int32_t amount_cents, int32_t night) {
    bench_entry entry = bench_cash(direction, amount_cents, night);
    entry.add.flags = LEDGER_SHARED_FLAG_BEFORE_COUNT;
    return bench_add(&entry);
}

static int64_t difference_of(uint32_t count) {
    money_ledger_shared_count_view view;
    if (!money_ledger_shared_count_view_of(bench_ledger(), count, &view)) return INT64_MIN;
    return view.difference_cents;
}

static void t_an_entry_before_a_later_count_needs_the_flag(ctest_t *test) {
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 10000, NIGHT), 1);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT + 1, 9400, false), 1);
    CHECK_EQ_I64(test, difference_of(1), -600);
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_OUT, 600, NIGHT), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_BEFORE_COUNT);
    CHECK_EQ_U64(test, bench_ledger()->n_entries, 1);
    CHECK_EQ_U64(test, add_flagged(LEDGER_SHARED_OUT, 600, NIGHT), 2);
    CHECK_EQ_U64(test, ledger_bench_answered().flags, LEDGER_SHARED_FLAG_BEFORE_COUNT);
    CHECK_EQ_STR(test, bench_order(), "e1 e2 c1");
    CHECK_EQ_I64(test, difference_of(1), 0);
    CHECK_EQ_I64(test, money_ledger_shared_count_of(bench_ledger(), 1)->book_cents, 10000);
}

static void t_a_count_goes_at_the_end_and_not_before_a_later_line(ctest_t *test) {
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 1000, NIGHT), 1);
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 1000, NIGHT + 2), 2);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT + 1, 1000, false), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_COUNT_NOT_LAST);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT + 2, 2000, false), 1);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT + 3, 2000, false), 2);
    CHECK_EQ_STR(test, bench_order(), "e1 e2 c1 c2");
    CHECK_EQ_U64(test, bench_record_cash(NIGHT + 2, 2000, false), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_COUNT_NOT_LAST);
}

static void t_a_void_before_a_count_needs_the_flag(ctest_t *test) {
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 5000, NIGHT), 1);
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_OUT, 700, NIGHT), 2);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 5000, true), 1);
    CHECK_EQ_U64(test, bench_void_entry(2, 0), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_BEFORE_COUNT);
    CHECK_EQ_U64(test, bench_void_entry(3, 0), 1);
    CHECK_EQ_I64(test, difference_of(1), 700);
    CHECK_EQ_U64(test, bench_void_entry(2, LEDGER_SHARED_FLAG_BEFORE_COUNT), 2);
    CHECK_EQ_I64(test, difference_of(1), 0);
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), 5000);
    CHECK_EQ_U64(test, money_ledger_shared_void_of(bench_ledger(), 2)->flags, LEDGER_SHARED_FLAG_BEFORE_COUNT);
}

CTEST_SUITE("ledger_position",
    {"an_entry_before_a_later_count_needs_the_flag", t_an_entry_before_a_later_count_needs_the_flag},
    {"a_count_goes_at_the_end_and_not_before_a_later_line", t_a_count_goes_at_the_end_and_not_before_a_later_line},
    {"a_void_before_a_count_needs_the_flag", t_a_void_before_a_count_needs_the_flag})
