#include "ctest/ctest.h"
#include "systems/money/money/ledger/tests/ledger_bench.h"

enum { NIGHT = BENCH_NIGHT };

static uint32_t add_flagged(int32_t night, int32_t amount_cents) {
    bench_entry entry = bench_cash(LEDGER_SHARED_OUT, amount_cents, night);
    entry.add.flags = LEDGER_SHARED_FLAG_BEFORE_COUNT;
    return bench_add(&entry);
}

static int64_t difference_of(uint32_t count) {
    money_ledger_shared_count_view view;
    if (!money_ledger_shared_count_view_of(bench_ledger(), count, &view)) return INT64_MIN;
    return view.difference_cents;
}

static bool open_with_voided_later_entry(void) {
    if (!bench_open()) return false;
    if (bench_add_cash(LEDGER_SHARED_IN, 52193, NIGHT) != 1) return false;
    if (bench_add_cash(LEDGER_SHARED_IN, 1, NIGHT + 7) != 2) return false;
    return bench_void_entry(2, 0) == 1;
}

static void t_a_voided_entry_on_a_later_night_does_not_block_a_count(ctest_t *test) {
    CHECK(test, open_with_voided_later_entry());
    CHECK_EQ_U64(test, bench_record_cash(NIGHT + 1, 52193, true), 1);
    CHECK_EQ_U64(test, money_ledger_shared_count_of(bench_ledger(), 1)->book_cents, 52193);
    CHECK_EQ_U64(test, money_ledger_shared_count_of(bench_ledger(), 1)->correction_entry, 0);
    CHECK_EQ_STR(test, bench_order(), "e1 c1 e2");
    CHECK_EQ_U64(test, bench_record_cash(NIGHT + 6, 52000, false), 2);
    CHECK_EQ_STR(test, bench_order(), "e1 c1 c2 e2");
    CHECK_EQ_I64(test, difference_of(2), -193);
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), 52193);
}

static void t_an_entry_not_voided_on_a_later_night_still_blocks_a_count(ctest_t *test) {
    CHECK(test, open_with_voided_later_entry());
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_OUT, 500, NIGHT + 3), 3);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT + 2, 0, false), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_COUNT_NOT_LAST);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT + 3, 51693, true), 1);
    CHECK_EQ_STR(test, bench_order(), "e1 e3 c1 e2");
}

static void t_a_count_never_skips_an_earlier_count(ctest_t *test) {
    CHECK(test, open_with_voided_later_entry());
    CHECK_EQ_U64(test, bench_record_cash(NIGHT + 4, 52193, false), 1);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT + 3, 52193, false), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_COUNT_NOT_LAST);
}

static void t_only_voided_entries_block_nothing(ctest_t *test) {
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 300, NIGHT + 5), 1);
    CHECK_EQ_U64(test, bench_void_entry(1, 0), 1);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 0, true), 1);
    CHECK_EQ_STR(test, bench_order(), "c1 e1");
    CHECK_EQ_I64(test, money_ledger_shared_last_night(bench_ledger()), NIGHT + 5);
}

static void t_a_settled_count_books_its_correction_right_after_it(ctest_t *test) {
    const money_ledger_shared_record *correction;
    CHECK(test, open_with_voided_later_entry());
    CHECK_EQ_U64(test, bench_record_cash(NIGHT + 1, 50000, true), 1);
    CHECK_EQ_U64(test, money_ledger_shared_count_of(bench_ledger(), 1)->correction_entry, 3);
    correction = money_ledger_shared_entry(bench_ledger(), 3);
    CHECK(test, correction != NULL);
    CHECK_EQ_I64(test, correction == NULL ? 0 : correction->amount_cents, 2193);
    CHECK_EQ_U64(test, correction == NULL ? 0 : correction->direction, LEDGER_SHARED_OUT);
    CHECK_EQ_STR(test, bench_order(), "e1 c1 e3 e2");
    CHECK_EQ_I64(test, difference_of(1), -2193);
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), 50000);
}

static void t_an_entry_before_such_a_count_still_needs_the_flag(ctest_t *test) {
    CHECK(test, open_with_voided_later_entry());
    CHECK_EQ_U64(test, bench_record_cash(NIGHT + 2, 52193, true), 1);
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_OUT, 700, NIGHT + 1), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_BEFORE_COUNT);
    CHECK_EQ_U64(test, add_flagged(NIGHT + 1, 700), 3);
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_OUT, 800, NIGHT + 4), 4);
    CHECK_EQ_STR(test, bench_order(), "e1 e3 c1 e4 e2");
    CHECK_EQ_I64(test, difference_of(1), 700);
}

static void t_an_entry_voided_before_a_count_changes_its_derived_difference(ctest_t *test) {
    CHECK(test, open_with_voided_later_entry());
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_OUT, 1000, NIGHT + 1), 3);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT + 2, 51193, true), 1);
    CHECK_EQ_I64(test, difference_of(1), 0);
    CHECK_EQ_U64(test, bench_void_entry(3, 0), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_BEFORE_COUNT);
    CHECK_EQ_U64(test, bench_void_entry(3, LEDGER_SHARED_FLAG_BEFORE_COUNT), 2);
    CHECK_EQ_I64(test, difference_of(1), -1000);
    CHECK_EQ_I64(test, money_ledger_shared_count_of(bench_ledger(), 1)->book_cents, 51193);
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), 52193);
}

static void t_a_voided_last_correction_needs_no_flag_and_keeps_its_count(ctest_t *test) {
    CHECK(test, open_with_voided_later_entry());
    CHECK_EQ_U64(test, bench_record_cash(NIGHT + 1, 52000, true), 1);
    CHECK_EQ_U64(test, bench_void_entry(3, 0), 2);
    CHECK_EQ_I64(test, difference_of(1), -193);
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), 52193);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT + 1, 52000, true), 2);
    CHECK_EQ_I64(test, difference_of(2), -193);
    CHECK_EQ_STR(test, bench_order(), "e1 c1 e3 c2 e4 e2");
}

CTEST_SUITE("ledger_voided_line",
    {"a_voided_entry_on_a_later_night_does_not_block_a_count", t_a_voided_entry_on_a_later_night_does_not_block_a_count},
    {"an_entry_not_voided_on_a_later_night_still_blocks_a_count",
     t_an_entry_not_voided_on_a_later_night_still_blocks_a_count},
    {"a_count_never_skips_an_earlier_count", t_a_count_never_skips_an_earlier_count},
    {"only_voided_entries_block_nothing", t_only_voided_entries_block_nothing},
    {"a_settled_count_books_its_correction_right_after_it", t_a_settled_count_books_its_correction_right_after_it},
    {"an_entry_before_such_a_count_still_needs_the_flag", t_an_entry_before_such_a_count_still_needs_the_flag},
    {"an_entry_voided_before_a_count_changes_its_derived_difference",
     t_an_entry_voided_before_a_count_changes_its_derived_difference},
    {"a_voided_last_correction_needs_no_flag_and_keeps_its_count",
     t_a_voided_last_correction_needs_no_flag_and_keeps_its_count})
