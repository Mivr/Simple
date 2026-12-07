#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ledger/tests/ledger_bench.h"

enum { NIGHT = BENCH_NIGHT };

static const int64_t full_of_max = (int64_t)LEDGER_SHARED_ENTRIES_CAP * LEDGER_SHARED_ENTRY_MAX_CENTS;
static money_ledger_shared_ledger filled;
static money_ledger_shared_totals totals;

static bool fill_with(uint8_t direction, int32_t amount_cents) {
    bench_fill(&filled, LEDGER_SHARED_ENTRIES_CAP, amount_cents);
    for (uint32_t slot = 0; slot < LEDGER_SHARED_ENTRIES_CAP; slot++) {
        filled.entries[slot].night = NIGHT;
        filled.entries[slot].direction = direction;
        if (direction == LEDGER_SHARED_OUT) filled.entries[slot].kind = LEDGER_SHARED_KIND_EXPENSE;
        if (direction == LEDGER_SHARED_OUT) filled.entries[slot].category = LEDGER_SHARED_CATEGORY_SUPPLIES;
    }
    return ledger_bench_preset(&filled);
}

static int64_t difference_of(uint32_t count) {
    money_ledger_shared_count_view view;
    if (!money_ledger_shared_count_view_of(bench_ledger(), count, &view)) return INT64_MIN;
    return view.difference_cents;
}

static void t_the_largest_amounts_are_accepted_and_one_cent_more_refused(ctest_t *test) {
    bench_entry entry = bench_cash(LEDGER_SHARED_OUT, LEDGER_SHARED_ENTRY_MAX_CENTS + 1, NIGHT);
    bench_entry taking = bench_cash(LEDGER_SHARED_IN, LEDGER_SHARED_ENTRY_MAX_CENTS + 1, NIGHT);
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_entry_refusal(&entry), LEDGER_REASON_BAD_AMOUNT);
    CHECK_EQ_U64(test, bench_entry_refusal(&taking), LEDGER_REASON_BAD_AMOUNT);
    entry.add.amount_cents = LEDGER_SHARED_ENTRY_MAX_CENTS;
    taking.add.amount_cents = LEDGER_SHARED_ENTRY_MAX_CENTS;
    CHECK_EQ_U64(test, bench_add(&entry), 1);
    CHECK_EQ_U64(test, bench_add(&taking), 2);
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), 0);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, LEDGER_SHARED_COUNT_MAX_CENTS + 1, false), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_BAD_AMOUNT);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, LEDGER_SHARED_COUNT_MAX_CENTS, false), 1);
    CHECK_EQ_I64(test, difference_of(1), LEDGER_SHARED_COUNT_MAX_CENTS);
}

static void t_pieces_up_to_the_count_limit_are_summed_in_64_bits(ctest_t *test) {
    bench_count count = bench_counting(NIGHT, LEDGER_SHARED_COUNT_MAX_CENTS, false);
    CHECK(test, bench_open());
    count.count.flags = LEDGER_SHARED_COUNT_HAS_PIECES;
    for (uint32_t slot = 0; slot < LEDGER_SHARED_DENOMINATIONS; slot++) count.count.pieces[slot] = LEDGER_PIECES_MAX;
    CHECK_EQ_U64(test, bench_count_refusal(&count), LEDGER_REASON_BAD_AMOUNT);
    memset(count.count.pieces, 0, sizeof count.count.pieces);
    count.count.pieces[0] = 200;
    CHECK_EQ_U64(test, bench_record_count(&count), 1);
    count.count.pieces[0] = 199;
    count.count.pieces[1] = 2;
    count.count.pieces[8] = 9999;
    count.count.coins_cents = 10000000 - 199 * 50000 - 2 * 20000 - 9999 * 100;
    CHECK(test, count.count.coins_cents < 0);
    CHECK_EQ_U64(test, bench_count_refusal(&count), LEDGER_REASON_BAD_AMOUNT);
}

static void t_a_balance_may_go_negative_and_a_count_settles_it(ctest_t *test) {
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_OUT, 5000, NIGHT), 1);
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), -5000);
    CHECK_EQ_I64(test, money_ledger_shared_balance_after(bench_ledger(), NIGHT), -5000);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 0, true), 1);
    CHECK_EQ_I64(test, money_ledger_shared_count_of(bench_ledger(), 1)->book_cents, -5000);
    CHECK_EQ_I64(test, difference_of(1), 5000);
    CHECK_EQ_U64(test, money_ledger_shared_entry(bench_ledger(), 2)->direction, LEDGER_SHARED_IN);
    CHECK_EQ_I64(test, money_ledger_shared_entry(bench_ledger(), 2)->amount_cents, 5000);
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), 0);
}

static void t_a_difference_of_exactly_the_limit_settles_both_ways(ctest_t *test) {
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, LEDGER_SHARED_ENTRY_MAX_CENTS, true), 1);
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), LEDGER_SHARED_ENTRY_MAX_CENTS);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 0, true), 2);
    CHECK_EQ_U64(test, money_ledger_shared_entry(bench_ledger(), 2)->direction, LEDGER_SHARED_OUT);
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), 0);
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, LEDGER_SHARED_ENTRY_MAX_CENTS, NIGHT), 3);
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 1, NIGHT), 4);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 0, true), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_BAD_AMOUNT);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 0, false), 3);
    CHECK_EQ_I64(test, difference_of(3), -(int64_t)LEDGER_SHARED_ENTRY_MAX_CENTS - 1);
}

static void t_a_full_ledger_of_the_largest_takings_stays_exact_beyond_32_bits(ctest_t *test) {
    CHECK(test, bench_open());
    CHECK(test, fill_with(LEDGER_SHARED_IN, LEDGER_SHARED_ENTRY_MAX_CENTS));
    CHECK(test, full_of_max > INT32_MAX);
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), full_of_max);
    CHECK(test, money_ledger_shared_totals_of(bench_ledger(), NIGHT, NIGHT, &totals));
    CHECK_EQ_I64(test, totals.in_cents, full_of_max);
    CHECK_EQ_U64(test, totals.in_entries, LEDGER_SHARED_ENTRIES_CAP);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, LEDGER_SHARED_COUNT_MAX_CENTS, true), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_BAD_AMOUNT);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, LEDGER_SHARED_COUNT_MAX_CENTS, false), 1);
    CHECK_EQ_I64(test, bench_counted().book_cents, full_of_max);
    CHECK_EQ_I64(test, difference_of(1), LEDGER_SHARED_COUNT_MAX_CENTS - full_of_max);
}

static void t_a_full_ledger_of_the_largest_payouts_stays_exact_and_negative(ctest_t *test) {
    CHECK(test, bench_open());
    CHECK(test, fill_with(LEDGER_SHARED_OUT, LEDGER_SHARED_ENTRY_MAX_CENTS));
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), -full_of_max);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 0, true), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_BAD_AMOUNT);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 0, false), 1);
    CHECK_EQ_I64(test, bench_counted().book_cents, -full_of_max);
    CHECK_EQ_I64(test, difference_of(1), full_of_max);
    CHECK(test, money_ledger_shared_totals_of(bench_ledger(), NIGHT, NIGHT, &totals));
    CHECK_EQ_I64(test, totals.out_cents, full_of_max);
    CHECK_EQ_I64(test, totals.closing_cents, -full_of_max);
}

CTEST_SUITE("ledger_amount",
    {"the_largest_amounts_are_accepted_and_one_cent_more_refused",
     t_the_largest_amounts_are_accepted_and_one_cent_more_refused},
    {"pieces_up_to_the_count_limit_are_summed_in_64_bits", t_pieces_up_to_the_count_limit_are_summed_in_64_bits},
    {"a_balance_may_go_negative_and_a_count_settles_it", t_a_balance_may_go_negative_and_a_count_settles_it},
    {"a_difference_of_exactly_the_limit_settles_both_ways", t_a_difference_of_exactly_the_limit_settles_both_ways},
    {"a_full_ledger_of_the_largest_takings_stays_exact_beyond_32_bits",
     t_a_full_ledger_of_the_largest_takings_stays_exact_beyond_32_bits},
    {"a_full_ledger_of_the_largest_payouts_stays_exact_and_negative",
     t_a_full_ledger_of_the_largest_payouts_stays_exact_and_negative})
