#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_sales_shared/tests/money_sales_shared_bench.h"

enum { NIGHT = BENCH_NIGHT, LISTED = 8 };

static const money_sales_shared_night *listed[LISTED];

static void put_sale(uint32_t receipt, int32_t night) {
    money_sales_receipt sale = sales_shared_bench_sale(receipt, night);
    (void)bench_put(&sale);
}

static void put_open(uint32_t receipt) {
    bench_given_receipt given = {.receipt = receipt, .night = NIGHT, .status = MONEY_RECEIPT_OPEN,
                                 .kind = MONEY_RECEIPT_SALE, .reg = MONEY_REG_BAR};
    money_sales_receipt open = bench_receipt(&given);
    (void)bench_put(&open);
}

static void put_nights_out_of_order(void) {
    sales_shared_bench_open();
    memset(listed, 0, sizeof listed);
    put_sale(1, NIGHT + 4);
    put_sale(2, NIGHT);
    (void)bench_totals(NIGHT - 3, 100, 200);
    put_sale(3, NIGHT + 2);
    put_sale(4, NIGHT + 9);
}

static void t_nights_are_kept_ascending(ctest_t *test) {
    put_nights_out_of_order();
    CHECK_EQ_U64(test, bench_sales()->n_nights, 5);
    CHECK_EQ_I64(test, bench_sales()->nights[0].night, NIGHT - 3);
    CHECK_EQ_I64(test, bench_sales()->nights[1].night, NIGHT);
    CHECK_EQ_I64(test, bench_sales()->nights[2].night, NIGHT + 2);
    CHECK_EQ_I64(test, bench_sales()->nights[3].night, NIGHT + 4);
    CHECK_EQ_I64(test, bench_sales()->nights[4].night, NIGHT + 9);
}

static void t_night_finds_a_record_or_null(ctest_t *test) {
    const money_sales_shared_sales *state;
    put_nights_out_of_order();
    state = bench_sales();
    CHECK(test, money_sales_shared_night_of(state, NIGHT + 2) == &state->nights[2]);
    CHECK(test, money_sales_shared_night_of(state, NIGHT - 3) == &state->nights[0]);
    CHECK(test, money_sales_shared_night_of(state, NIGHT + 1) == NULL);
    CHECK(test, money_sales_shared_night_of(state, NIGHT + 10) == NULL);
    CHECK(test, money_sales_shared_night_of(NULL, NIGHT) == NULL);
}

static void t_nights_between_is_inclusive_ascending_and_capped(ctest_t *test) {
    money_sales_shared_range wide = {.first_night = NIGHT, .last_night = NIGHT + 4};
    money_sales_shared_range far = {.first_night = NIGHT + 1, .last_night = NIGHT + 100};
    money_sales_shared_range gap = {.first_night = NIGHT + 5, .last_night = NIGHT + 8};
    money_sales_shared_range single = {.first_night = NIGHT + 9, .last_night = NIGHT + 9};
    put_nights_out_of_order();
    CHECK_EQ_U64(test, money_sales_shared_nights_between(bench_sales(), &wide, listed, LISTED), 3);
    CHECK_EQ_I64(test, listed[0]->night, NIGHT);
    CHECK_EQ_I64(test, listed[2]->night, NIGHT + 4);
    CHECK_EQ_U64(test, money_sales_shared_nights_between(bench_sales(), &far, listed, 2), 2);
    CHECK_EQ_I64(test, listed[0]->night, NIGHT + 2);
    CHECK_EQ_I64(test, listed[1]->night, NIGHT + 4);
    CHECK_EQ_U64(test, money_sales_shared_nights_between(bench_sales(), &gap, listed, LISTED), 0);
    CHECK_EQ_U64(test, money_sales_shared_nights_between(bench_sales(), &single, listed, LISTED), 1);
}

static void t_nights_between_refuses_bad_input(ctest_t *test) {
    money_sales_shared_range wide = {.first_night = NIGHT, .last_night = NIGHT + 4};
    money_sales_shared_range backwards = {.first_night = NIGHT + 4, .last_night = NIGHT};
    put_nights_out_of_order();
    CHECK_EQ_U64(test, money_sales_shared_nights_between(NULL, &wide, listed, LISTED), 0);
    CHECK_EQ_U64(test, money_sales_shared_nights_between(bench_sales(), NULL, listed, LISTED), 0);
    CHECK_EQ_U64(test, money_sales_shared_nights_between(bench_sales(), &wide, NULL, LISTED), 0);
    CHECK_EQ_U64(test, money_sales_shared_nights_between(bench_sales(), &wide, listed, 0), 0);
    CHECK_EQ_U64(test, money_sales_shared_nights_between(bench_sales(), &backwards, listed, LISTED), 0);
}

static void t_night_is_final_from_the_end_of_the_night(ctest_t *test) {
    int64_t end = sales_shared_bench_start(NIGHT + 1);
    sales_shared_bench_open();
    put_sale(1, NIGHT);
    (void)sales_shared_bench_mark(end - 1);
    CHECK(test, !money_sales_shared_night_final(bench_sales(), NIGHT));
    CHECK(test, money_sales_shared_night_final(bench_sales(), NIGHT - 1));
    (void)sales_shared_bench_mark(end);
    CHECK(test, money_sales_shared_night_final(bench_sales(), NIGHT));
    CHECK(test, !money_sales_shared_night_final(bench_sales(), NIGHT + 1));
}

static void t_a_totals_night_is_final_and_bad_input_is_not(ctest_t *test) {
    sales_shared_bench_open();
    (void)bench_totals(NIGHT, 100, 200);
    CHECK(test, money_sales_shared_night_final(bench_sales(), NIGHT));
    CHECK(test, !money_sales_shared_night_final(bench_sales(), NIGHT + 1));
    (void)sales_shared_bench_mark(sales_shared_bench_start(MONEY_NIGHT_MAX + 1));
    CHECK(test, money_sales_shared_night_final(bench_sales(), MONEY_NIGHT_MAX));
    CHECK(test, !money_sales_shared_night_final(bench_sales(), MONEY_NIGHT_MAX + 1));
    CHECK(test, !money_sales_shared_night_final(bench_sales(), MONEY_NIGHT_MIN - 1));
    CHECK(test, !money_sales_shared_night_final(NULL, NIGHT));
}

static void t_open_receipts_do_not_stop_a_night_from_being_final(ctest_t *test) {
    sales_shared_bench_open();
    put_open(5);
    (void)sales_shared_bench_mark(sales_shared_bench_start(NIGHT + 1));
    CHECK(test, money_sales_shared_night_final(bench_sales(), NIGHT));
}

static void t_nights_full_and_taken_up_to_report_the_state(ctest_t *test) {
    sales_shared_bench_open();
    CHECK(test, !money_sales_shared_nights_full(bench_sales()));
    CHECK(test, !money_sales_shared_nights_full(NULL));
    bench_sales_to_change()->n_nights = MONEY_SALES_SHARED_NIGHTS_CAP;
    CHECK(test, money_sales_shared_nights_full(bench_sales()));
    sales_shared_bench_open();
    CHECK_EQ_I64(test, money_sales_shared_taken_up_to(bench_sales()), 0);
    (void)sales_shared_bench_mark(sales_shared_bench_start(NIGHT) + 77);
    CHECK_EQ_I64(test, money_sales_shared_taken_up_to(bench_sales()), sales_shared_bench_start(NIGHT) + 77);
    CHECK_EQ_I64(test, money_sales_shared_taken_up_to(NULL), 0);
}

static void t_receipt_returns_the_kept_record(ctest_t *test) {
    const money_sales_shared_kept *kept;
    sales_shared_bench_open();
    put_sale(31, NIGHT);
    kept = money_sales_shared_receipt(bench_sales(), 31);
    CHECK(test, kept != NULL);
    CHECK_EQ_I64(test, kept->night, NIGHT);
    CHECK_EQ_U64(test, kept->status, MONEY_RECEIPT_COMPLETE);
    CHECK_EQ_I64(test, kept->card_cents, 3400);
    CHECK(test, money_sales_shared_receipt(bench_sales(), 32) == NULL);
    CHECK(test, money_sales_shared_receipt(bench_sales(), 0) == NULL);
    CHECK(test, money_sales_shared_receipt(NULL, 31) == NULL);
}

static void t_open_receipts_lists_the_lowest_ids_ascending(ctest_t *test) {
    uint32_t identifiers[4] = {0};
    sales_shared_bench_open();
    put_open(50);
    put_sale(10, NIGHT);
    put_open(7);
    put_open(30);
    put_open(9);
    CHECK_EQ_U64(test, money_sales_shared_open_receipts(bench_sales(), identifiers, 4), 4);
    CHECK_EQ_U64(test, identifiers[0], 7);
    CHECK_EQ_U64(test, identifiers[1], 9);
    CHECK_EQ_U64(test, identifiers[2], 30);
    CHECK_EQ_U64(test, identifiers[3], 50);
    CHECK_EQ_U64(test, money_sales_shared_open_receipts(bench_sales(), identifiers, 2), 2);
    CHECK_EQ_U64(test, identifiers[0], 7);
    CHECK_EQ_U64(test, identifiers[1], 9);
}

static void t_open_receipts_refuses_bad_input(ctest_t *test) {
    uint32_t identifiers[2] = {0};
    sales_shared_bench_open();
    put_open(5);
    CHECK_EQ_U64(test, money_sales_shared_open_receipts(NULL, identifiers, 2), 0);
    CHECK_EQ_U64(test, money_sales_shared_open_receipts(bench_sales(), NULL, 2), 0);
    CHECK_EQ_U64(test, money_sales_shared_open_receipts(bench_sales(), identifiers, 0), 0);
    CHECK_EQ_U64(test, money_sales_shared_open_receipts(bench_sales(), identifiers, 2), 1);
}

static void t_frozen_up_to_reports_the_state(ctest_t *test) {
    sales_shared_bench_open();
    CHECK_EQ_I64(test, money_sales_shared_frozen_up_to(bench_sales()), 0);
    bench_sales_to_change()->frozen_up_to_night = NIGHT;
    CHECK_EQ_I64(test, money_sales_shared_frozen_up_to(bench_sales()), NIGHT);
    CHECK_EQ_I64(test, money_sales_shared_frozen_up_to(NULL), 0);
}

CTEST_SUITE("money_sales_shared_select",
    {"nights_are_kept_ascending", t_nights_are_kept_ascending},
    {"night_finds_a_record_or_null", t_night_finds_a_record_or_null},
    {"nights_between_is_inclusive_ascending_and_capped", t_nights_between_is_inclusive_ascending_and_capped},
    {"nights_between_refuses_bad_input", t_nights_between_refuses_bad_input},
    {"night_is_final_from_the_end_of_the_night", t_night_is_final_from_the_end_of_the_night},
    {"a_totals_night_is_final_and_bad_input_is_not", t_a_totals_night_is_final_and_bad_input_is_not},
    {"open_receipts_do_not_stop_a_night_from_being_final", t_open_receipts_do_not_stop_a_night_from_being_final},
    {"nights_full_and_taken_up_to_report_the_slice", t_nights_full_and_taken_up_to_report_the_state},
    {"receipt_returns_the_kept_record", t_receipt_returns_the_kept_record},
    {"open_receipts_lists_the_lowest_ids_ascending", t_open_receipts_lists_the_lowest_ids_ascending},
    {"open_receipts_refuses_bad_input", t_open_receipts_refuses_bad_input},
    {"frozen_up_to_reports_the_slice", t_frozen_up_to_reports_the_state})
