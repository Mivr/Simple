#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_sales_shared/tests/money_sales_shared_bench.h"

enum { NIGHT = BENCH_NIGHT };

static money_sales_shared_sales before;
static money_sales_shared_sales preset;

static bool unchanged_but_rejected(uint32_t rejected) {
    static money_sales_shared_sales expected;
    memcpy(&expected, &before, sizeof expected);
    expected.n_rejected = before.n_rejected + rejected;
    return memcmp(bench_sales(), &expected, sizeof expected) == 0;
}

static void start_with_a_sale(void) {
    money_sales_receipt sale = sales_shared_bench_sale(11, NIGHT);
    sales_shared_bench_open();
    bench_put(&sale);
    memcpy(&before, bench_sales(), sizeof before);
}

static void t_a_night_outside_the_range_is_counted_and_changes_nothing(ctest_t *test) {
    static const int32_t nights[] = {MONEY_NIGHT_MIN - 1, MONEY_NIGHT_MAX + 1, 0, -1, INT32_MIN, INT32_MAX};
    start_with_a_sale();
    for (uint32_t index = 0; index < sizeof nights / sizeof nights[0]; index++) {
        money_sales_receipt sale = sales_shared_bench_sale(12, nights[index]);
        CHECK_EQ_I64(test, bench_put(&sale), EVTEST_OK);
        CHECK_EQ_I64(test, bench_totals(nights[index], 1, 1), EVTEST_OK);
    }
    CHECK(test, unchanged_but_rejected(12));
}

static void t_the_first_and_the_last_night_of_the_range_are_stored(ctest_t *test) {
    start_with_a_sale();
    CHECK_EQ_I64(test, bench_totals(MONEY_NIGHT_MIN, 5, 6), EVTEST_OK);
    CHECK_EQ_I64(test, bench_totals(MONEY_NIGHT_MAX, 7, 8), EVTEST_OK);
    CHECK(test, money_sales_shared_night_of(bench_sales(), MONEY_NIGHT_MIN) != NULL);
    CHECK(test, money_sales_shared_night_of(bench_sales(), MONEY_NIGHT_MAX) != NULL);
    CHECK_EQ_U64(test, bench_sales()->n_nights, 3);
    CHECK_EQ_U64(test, bench_sales()->n_rejected, 0);
}

static void t_a_receipt_with_an_extreme_field_is_counted_and_changes_nothing(ctest_t *test) {
    static const int32_t amounts[] = {INT32_MIN, -1, MONEY_RECEIPT_MAX_CENTS + 1, INT32_MAX};
    start_with_a_sale();
    for (uint32_t index = 0; index < sizeof amounts / sizeof amounts[0]; index++) {
        money_sales_receipt sale = sales_shared_bench_sale(12, NIGHT);
        bench_amounts(&sale, &(bench_cents){amounts[index], 0, 0, 0});
        CHECK_EQ_I64(test, bench_put(&sale), EVTEST_OK);
        bench_amounts(&sale, &(bench_cents){100, 0, 0, amounts[index]});
        CHECK_EQ_I64(test, bench_put(&sale), EVTEST_OK);
    }
    CHECK(test, unchanged_but_rejected(8));
}

static void t_a_receipt_with_an_extreme_time_is_counted_and_changes_nothing(ctest_t *test) {
    static const int64_t times[] = {INT64_MIN, -1, 0, INT64_MAX, INT64_MAX - 1};
    start_with_a_sale();
    for (uint32_t index = 0; index < sizeof times / sizeof times[0]; index++) {
        money_sales_receipt sale = sales_shared_bench_sale(12, NIGHT);
        sale.complete_utc = times[index];
        CHECK_EQ_I64(test, bench_put(&sale), EVTEST_OK);
    }
    CHECK(test, unchanged_but_rejected(5));
}

static void t_a_receipt_with_a_code_outside_its_range_is_counted(ctest_t *test) {
    money_sales_receipt reg = sales_shared_bench_sale(12, NIGHT);
    money_sales_receipt status = sales_shared_bench_sale(12, NIGHT);
    money_sales_receipt kind = sales_shared_bench_sale(12, NIGHT);
    money_sales_receipt reserved = sales_shared_bench_sale(12, NIGHT);
    start_with_a_sale();
    reg.reg = 4;
    status.status = 0;
    kind.kind = 3;
    reserved.reserved[4] = 1;
    CHECK_EQ_I64(test, bench_put(&reg), EVTEST_OK);
    CHECK_EQ_I64(test, bench_put(&status), EVTEST_OK);
    CHECK_EQ_I64(test, bench_put(&kind), EVTEST_OK);
    sales_shared_bench_direct(MONEY_SALES_RECEIPT_SET, &reserved, sizeof reserved);
    CHECK(test, unchanged_but_rejected(4));
}

static void t_a_tip_above_the_payments_is_counted_and_changes_nothing(ctest_t *test) {
    money_sales_receipt sale = sales_shared_bench_sale(12, NIGHT);
    start_with_a_sale();
    bench_amounts(&sale, &(bench_cents){100, 200, 0, 301});
    CHECK_EQ_I64(test, bench_put(&sale), EVTEST_OK);
    bench_amounts(&sale, &(bench_cents){100, 200, 0, 300});
    CHECK_EQ_I64(test, bench_put(&sale), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sales()->n_rejected, 1);
    CHECK_EQ_U64(test, bench_sales()->n_kept, 2);
}

static void t_a_complete_receipt_in_another_night_is_counted(ctest_t *test) {
    money_sales_receipt sale = sales_shared_bench_sale(12, NIGHT);
    start_with_a_sale();
    sale.complete_utc = sales_shared_bench_start(NIGHT + 1);
    CHECK_EQ_I64(test, bench_put(&sale), EVTEST_OK);
    sale.complete_utc = sales_shared_bench_start(NIGHT) - 1;
    CHECK_EQ_I64(test, bench_put(&sale), EVTEST_OK);
    CHECK(test, unchanged_but_rejected(2));
}

static void t_totals_with_a_reserved_word_or_an_extreme_amount_are_counted(ctest_t *test) {
    money_sales_night_totals reserved = bench_totals_of(NIGHT + 3, 1, 1);
    static const int64_t amounts[] = {INT64_MIN, -1, MONEY_NIGHT_MAX_CENTS + 1, INT64_MAX};
    start_with_a_sale();
    reserved.reserved = 1;
    sales_shared_bench_direct(MONEY_SALES_NIGHT_TOTALS_SET, &reserved, sizeof reserved);
    for (uint32_t index = 0; index < sizeof amounts / sizeof amounts[0]; index++) {
        CHECK_EQ_I64(test, bench_totals(NIGHT + 3, amounts[index], 1), EVTEST_OK);
        CHECK_EQ_I64(test, bench_totals(NIGHT + 3, 1, amounts[index]), EVTEST_OK);
    }
    CHECK(test, unchanged_but_rejected(9));
}

static void t_a_mark_of_any_value_keeps_the_maximum(ctest_t *test) {
    start_with_a_sale();
    CHECK_EQ_I64(test, sales_shared_bench_mark(INT64_MIN), EVTEST_OK);
    CHECK_EQ_I64(test, sales_shared_bench_mark(-1), EVTEST_OK);
    CHECK_EQ_I64(test, bench_sales()->taken_up_to_utc, 0);
    CHECK_EQ_I64(test, sales_shared_bench_mark(INT64_MAX), EVTEST_OK);
    CHECK_EQ_I64(test, sales_shared_bench_mark(5), EVTEST_OK);
    CHECK_EQ_I64(test, bench_sales()->taken_up_to_utc, INT64_MAX);
    CHECK(test, money_sales_shared_night_final(bench_sales(), MONEY_NIGHT_MAX));
}

static void t_a_rejection_of_an_unknown_night_counts_only_itself(ctest_t *test) {
    start_with_a_sale();
    CHECK_EQ_I64(test, sales_shared_bench_rejected(0, INT32_MIN, MONEY_SALES_SHARED_REJECT_TOO_OLD), EVTEST_OK);
    CHECK_EQ_I64(test, sales_shared_bench_rejected(UINT32_MAX, INT32_MAX, 255), EVTEST_OK);
    CHECK(test, unchanged_but_rejected(2));
}

static void fill_a_full_state(void) {
    memset(&preset, 0, sizeof preset);
    for (uint32_t index = 0; index < MONEY_SALES_SHARED_NIGHTS_CAP; index++) {
        preset.nights[index].night = BENCH_FIRST_NIGHT + (int32_t)index;
        preset.nights[index].source = MONEY_SOURCE_TOTALS;
    }
    for (uint32_t index = 0; index < MONEY_SALES_SHARED_KEPT_CAP; index++) {
        preset.kept[index] = (money_sales_shared_kept){.receipt = 100000u + index, .night = NIGHT,
                                                       .status = MONEY_RECEIPT_OPEN, .reg = MONEY_REG_BAR,
                                                       .kind = MONEY_RECEIPT_SALE};
    }
    preset.n_nights = MONEY_SALES_SHARED_NIGHTS_CAP;
    preset.n_kept = MONEY_SALES_SHARED_KEPT_CAP;
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    money_sales_receipt outside = sales_shared_bench_sale(7, BENCH_FIRST_NIGHT + MONEY_SALES_SHARED_NIGHTS_CAP);
    sales_shared_bench_open();
    fill_a_full_state();
    CHECK(test, sales_shared_bench_preset(&preset));
    CHECK_EQ_I64(test, bench_put(&outside), EVTEST_OK);
    CHECK_EQ_I64(test, bench_totals(BENCH_FIRST_NIGHT - 1, 1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, bench_totals(BENCH_FIRST_NIGHT + MONEY_SALES_SHARED_NIGHTS_CAP, 1, 1), EVTEST_OK);
    preset.n_rejected = 3;
    CHECK_EQ_MEM(test, bench_sales(), sizeof preset, &preset, sizeof preset);
}

static void t_a_stored_night_count_past_the_array_never_indexes_past_it(ctest_t *test) {
    money_sales_receipt known = sales_shared_bench_sale(7, BENCH_FIRST_NIGHT + 5);
    money_sales_receipt other = sales_shared_bench_sale(8, BENCH_FIRST_NIGHT + MONEY_SALES_SHARED_NIGHTS_CAP + 5);
    sales_shared_bench_open();
    fill_a_full_state();
    preset.n_nights = UINT32_MAX;
    CHECK(test, sales_shared_bench_preset(&preset));
    CHECK_EQ_I64(test, bench_put(&known), EVTEST_OK);
    CHECK_EQ_I64(test, bench_put(&other), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sales()->n_nights, UINT32_MAX);
    CHECK_EQ_U64(test, bench_sales()->n_rejected, 1);
    CHECK(test, money_sales_shared_night_of(bench_sales(), BENCH_FIRST_NIGHT + 5) != NULL);
    CHECK(test, money_sales_shared_nights_full(bench_sales()));
}

static void t_a_stored_ring_position_past_the_ring_wraps_into_it(ctest_t *test) {
    money_sales_receipt sale = sales_shared_bench_sale(7, NIGHT);
    sales_shared_bench_open();
    memset(&preset, 0, sizeof preset);
    preset.kept_next = UINT32_MAX;
    preset.n_kept = UINT32_MAX;
    CHECK(test, sales_shared_bench_preset(&preset));
    CHECK_EQ_I64(test, bench_put(&sale), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sales()->kept[MONEY_SALES_SHARED_KEPT_CAP - 1u].receipt, 7);
    CHECK_EQ_U64(test, bench_sales()->kept_next, 0);
    CHECK_EQ_U64(test, bench_sales()->n_kept, UINT32_MAX);
}

CTEST_SUITE("money_sales_shared_range",
    {"a_night_outside_the_range_is_counted_and_changes_nothing", t_a_night_outside_the_range_is_counted_and_changes_nothing},
    {"the_first_and_the_last_night_of_the_range_are_stored", t_the_first_and_the_last_night_of_the_range_are_stored},
    {"a_receipt_with_an_extreme_field_is_counted_and_changes_nothing",
     t_a_receipt_with_an_extreme_field_is_counted_and_changes_nothing},
    {"a_receipt_with_an_extreme_time_is_counted_and_changes_nothing",
     t_a_receipt_with_an_extreme_time_is_counted_and_changes_nothing},
    {"a_receipt_with_a_code_outside_its_range_is_counted", t_a_receipt_with_a_code_outside_its_range_is_counted},
    {"a_tip_above_the_payments_is_counted_and_changes_nothing", t_a_tip_above_the_payments_is_counted_and_changes_nothing},
    {"a_complete_receipt_in_another_night_is_counted", t_a_complete_receipt_in_another_night_is_counted},
    {"totals_with_a_reserved_word_or_an_extreme_amount_are_counted",
     t_totals_with_a_reserved_word_or_an_extreme_amount_are_counted},
    {"a_mark_of_any_value_keeps_the_maximum", t_a_mark_of_any_value_keeps_the_maximum},
    {"a_rejection_of_an_unknown_night_counts_only_itself", t_a_rejection_of_an_unknown_night_counts_only_itself},
    {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
     t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
    {"a_stored_night_count_past_the_array_never_indexes_past_it",
     t_a_stored_night_count_past_the_array_never_indexes_past_it},
    {"a_stored_ring_position_past_the_ring_wraps_into_it", t_a_stored_ring_position_past_the_ring_wraps_into_it})
