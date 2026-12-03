#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_money/tests/outside_money_bench.h"

static outside_money_money image;

static const outside_money_money *state(void) {
    return outside_money_bench_state();
}

static bool put(uint32_t receipt, uint8_t status) {
    money_sales_receipt made = outside_money_bench_receipt(receipt, status, BENCH_NIGHT);
    return outside_money_bench_receipt_set(&made);
}

static void t_open_receipts_as_before(ctest_t *test) {
    uint32_t ids[4] = {0};
    CHECK(test, outside_money_bench_open());
    CHECK(test, put(50, MONEY_RECEIPT_OPEN) && put(10, MONEY_RECEIPT_COMPLETE) && put(7, MONEY_RECEIPT_OPEN));
    CHECK(test, put(30, MONEY_RECEIPT_OPEN) && put(9, MONEY_RECEIPT_OPEN));
    CHECK_EQ_U64(test, outside_money_open_receipts(state(), ids, 4), 4);
    CHECK_EQ_U64(test, ids[0], 7);
    CHECK_EQ_U64(test, ids[1], 9);
    CHECK_EQ_U64(test, ids[2], 30);
    CHECK_EQ_U64(test, ids[3], 50);
    CHECK_EQ_U64(test, outside_money_open_receipts(state(), ids, 2), 2);
    CHECK_EQ_U64(test, ids[0], 7);
    CHECK_EQ_U64(test, ids[1], 9);
    CHECK(test, put(9, MONEY_RECEIPT_COMPLETE) && put(30, MONEY_RECEIPT_VOID));
    CHECK_EQ_U64(test, outside_money_open_receipts(state(), ids, 4), 2);
    CHECK_EQ_U64(test, ids[1], 50);
}

static void t_open_receipts_refuses_bad_input(ctest_t *test) {
    uint32_t ids[2] = {0};
    CHECK(test, outside_money_bench_open() && put(5, MONEY_RECEIPT_OPEN));
    CHECK_EQ_U64(test, outside_money_open_receipts(NULL, ids, 2), 0);
    CHECK_EQ_U64(test, outside_money_open_receipts(state(), NULL, 2), 0);
    CHECK_EQ_U64(test, outside_money_open_receipts(state(), ids, 0), 0);
}

static void t_a_receipt_is_kept_with_its_status_and_time(ctest_t *test) {
    money_sales_receipt complete = outside_money_bench_receipt(31, MONEY_RECEIPT_COMPLETE, BENCH_NIGHT);
    CHECK(test, outside_money_bench_open() && outside_money_bench_receipt_set(&complete));
    const money_sales_receipt *kept = outside_money_receipt(state(), 31);
    CHECK(test, kept != NULL);
    CHECK_EQ_MEM(test, kept, sizeof *kept, &complete, sizeof complete);
    CHECK(test, outside_money_receipt(state(), 32) == NULL);
    CHECK(test, outside_money_receipt(state(), 0) == NULL);
    CHECK(test, put(31, MONEY_RECEIPT_OPEN));
    CHECK_EQ_U64(test, outside_money_receipt(state(), 31)->status, MONEY_RECEIPT_OPEN);
    CHECK_EQ_I64(test, outside_money_receipt(state(), 31)->complete_utc, 0);
    CHECK_EQ_U64(test, state()->sales.n_kept, 1);
    CHECK_EQ_U64(test, state()->sales.n_nights, 1);
}

static void t_a_void_receipt_keeps_no_amounts(ctest_t *test) {
    money_sales_receipt voided = outside_money_bench_receipt(4, MONEY_RECEIPT_VOID, BENCH_NIGHT);
    voided.tip_cents = 99999999;
    voided.complete_utc = 77;
    CHECK(test, outside_money_bench_open() && outside_money_bench_receipt_set(&voided));
    const money_sales_receipt *kept = outside_money_receipt(state(), 4);
    CHECK(test, kept != NULL);
    CHECK_EQ_I64(test, kept->cash_cents + kept->tip_cents, 0);
    CHECK_EQ_I64(test, kept->complete_utc, 0);
    CHECK_EQ_U64(test, state()->sales.n_rejected, 0);
}

static void t_a_malformed_receipt_only_counts_a_rejection(ctest_t *test) {
    money_sales_receipt bad[6];
    for (unsigned index = 0; index < 6u; index++) bad[index] = outside_money_bench_receipt(8, MONEY_RECEIPT_OPEN, BENCH_NIGHT);
    bad[0].receipt = 0;
    bad[1].tip_cents = bad[1].cash_cents + 1;
    bad[2].night = MONEY_NIGHT_MIN - 1;
    bad[3].complete_utc = -1;
    bad[4].status = MONEY_RECEIPT_COMPLETE;
    bad[5].cash_cents = MONEY_RECEIPT_MAX_CENTS + 1;
    CHECK(test, outside_money_bench_open());
    for (unsigned index = 0; index < 6u; index++) outside_money_bench_fold_direct(outside_money_bench_state_to_change(),
                                                                                 OUTSIDE_FOREIGN_MONEY_SALES_RECEIPT_SET, &bad[index]);
    CHECK_EQ_U64(test, state()->sales.n_rejected, 6);
    CHECK_EQ_U64(test, state()->sales.n_kept, 0);
    CHECK(test, outside_money_receipt(state(), 8) == NULL);
}

static void t_a_complete_receipt_out_of_its_night_is_rejected(ctest_t *test) {
    money_sales_receipt complete = outside_money_bench_receipt(3, MONEY_RECEIPT_COMPLETE, BENCH_NIGHT);
    complete.night = BENCH_NIGHT + 1;
    CHECK(test, outside_money_bench_open() && outside_money_bench_receipt_set(&complete));
    CHECK_EQ_U64(test, state()->sales.n_rejected, 1);
    complete.night = BENCH_NIGHT;
    complete.complete_utc = 0;
    CHECK(test, outside_money_bench_receipt_set(&complete));
    CHECK_EQ_U64(test, state()->sales.n_rejected, 2);
}

static void t_the_ring_of_4096_forgets_the_oldest_receipt(ctest_t *test) {
    CHECK(test, outside_money_bench_open());
    image = *state();
    for (uint32_t slot = 0; slot < OUTSIDE_MONEY_KEPT_CAP; slot++) {
        image.sales.kept[slot] = outside_money_bench_receipt(slot + 1u, MONEY_RECEIPT_OPEN, BENCH_NIGHT);
    }
    image.sales.n_kept = OUTSIDE_MONEY_KEPT_CAP;
    image.sales.nights[0] = BENCH_NIGHT;
    image.sales.n_nights = 1;
    CHECK_EQ_I64(test, outside_money_bench_preset(&image), EVTEST_OK);
    CHECK(test, put(OUTSIDE_MONEY_KEPT_CAP + 1u, MONEY_RECEIPT_OPEN));
    CHECK(test, outside_money_receipt(state(), 1) == NULL);
    CHECK(test, outside_money_receipt(state(), OUTSIDE_MONEY_KEPT_CAP + 1u) == &state()->sales.kept[0]);
    CHECK_EQ_U64(test, state()->sales.kept_next, 1);
    CHECK_EQ_U64(test, state()->sales.n_kept, OUTSIDE_MONEY_KEPT_CAP);
    CHECK(test, put(2, MONEY_RECEIPT_COMPLETE));
    CHECK_EQ_U64(test, state()->sales.kept_next, 1);
}

static void t_a_new_night_with_1024_held_is_rejected(ctest_t *test) {
    CHECK(test, outside_money_bench_open());
    image = *state();
    for (uint32_t index = 0; index < OUTSIDE_MONEY_SALES_NIGHTS_CAP; index++) image.sales.nights[index] = BENCH_NIGHT + (int32_t)index;
    image.sales.n_nights = OUTSIDE_MONEY_SALES_NIGHTS_CAP;
    CHECK_EQ_I64(test, outside_money_bench_preset(&image), EVTEST_OK);
    money_sales_receipt late = outside_money_bench_receipt(1, MONEY_RECEIPT_OPEN, BENCH_NIGHT + OUTSIDE_MONEY_SALES_NIGHTS_CAP);
    CHECK(test, outside_money_bench_receipt_set(&late));
    CHECK_EQ_U64(test, state()->sales.n_rejected, 1);
    CHECK(test, put(1, MONEY_RECEIPT_OPEN));
    CHECK_EQ_U64(test, state()->sales.n_kept, 1);
    CHECK_EQ_U64(test, state()->sales.n_nights, OUTSIDE_MONEY_SALES_NIGHTS_CAP);
}

static void t_nights_are_held_in_order(ctest_t *test) {
    money_sales_receipt later = outside_money_bench_receipt(1, MONEY_RECEIPT_OPEN, BENCH_NIGHT + 5);
    money_sales_receipt earlier = outside_money_bench_receipt(2, MONEY_RECEIPT_OPEN, BENCH_NIGHT);
    money_sales_receipt middle = outside_money_bench_receipt(3, MONEY_RECEIPT_OPEN, BENCH_NIGHT + 2);
    CHECK(test, outside_money_bench_open());
    CHECK(test, outside_money_bench_receipt_set(&later) && outside_money_bench_receipt_set(&earlier));
    CHECK(test, outside_money_bench_receipt_set(&middle) && outside_money_bench_receipt_set(&middle));
    CHECK_EQ_U64(test, state()->sales.n_nights, 3);
    CHECK_EQ_I64(test, state()->sales.nights[0], BENCH_NIGHT);
    CHECK_EQ_I64(test, state()->sales.nights[1], BENCH_NIGHT + 2);
    CHECK_EQ_I64(test, state()->sales.nights[2], BENCH_NIGHT + 5);
}

static void t_the_taken_up_to_mark_keeps_its_maximum(ctest_t *test) {
    CHECK(test, outside_money_bench_open());
    CHECK(test, outside_money_bench_sales_mark(BENCH_NOW) && outside_money_bench_sales_mark(BENCH_NOW - 100));
    CHECK_EQ_I64(test, outside_money_sales_taken_up_to(state()), BENCH_NOW);
    CHECK(test, outside_money_bench_sales_mark(BENCH_NOW + 5));
    CHECK_EQ_I64(test, outside_money_sales_taken_up_to(state()), BENCH_NOW + 5);
    CHECK_EQ_U64(test, state()->sales.n_rejected, 0);
}

CTEST_SUITE("outside_money_sales",
    {"open_receipts_as_before", t_open_receipts_as_before},
    {"open_receipts_refuses_bad_input", t_open_receipts_refuses_bad_input},
    {"a_receipt_is_kept_with_its_status_and_time", t_a_receipt_is_kept_with_its_status_and_time},
    {"a_void_receipt_keeps_no_amounts", t_a_void_receipt_keeps_no_amounts},
    {"a_malformed_receipt_only_counts_a_rejection", t_a_malformed_receipt_only_counts_a_rejection},
    {"a_complete_receipt_out_of_its_night_is_rejected", t_a_complete_receipt_out_of_its_night_is_rejected},
    {"the_ring_of_4096_forgets_the_oldest_receipt", t_the_ring_of_4096_forgets_the_oldest_receipt},
    {"a_new_night_with_1024_held_is_rejected", t_a_new_night_with_1024_held_is_rejected},
    {"nights_are_held_in_order", t_nights_are_held_in_order},
    {"the_taken_up_to_mark_keeps_its_maximum", t_the_taken_up_to_mark_keeps_its_maximum})
