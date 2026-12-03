#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_bank/tests/money_bank_bench.h"

enum { NIGHT = MONEY_BANK_BENCH_NIGHT };

static bool name_is(uint8_t status, const char *expected) {
    return money_bank_bench_is(money_bank_status_name(status), expected);
}

static void fold_nights(void) {
    money_bank_bench_direct_reset();
    for (uint32_t number = 0; number < 6; number++) {
        bank_cardpay_sale sale = money_bank_bench_sale(number + 1u, NIGHT + (int32_t)(2u * number), 100);
        (void)money_bank_bench_direct_sale(&sale);
    }
}

static void fold_burst(void) {
    int64_t evening = money_bank_bench_evening(NIGHT);
    bank_cardpay_sale sales[5];
    sales[0] = money_bank_bench_sale_at(9, evening + 30, 100);
    sales[1] = money_bank_bench_sale_at(4, evening + 10, 200);
    sales[2] = money_bank_bench_sale_at(7, evening + 10, 300);
    sales[3] = money_bank_bench_sale_at(2, evening + 20, 400);
    sales[4] = money_bank_bench_sale_at(5, evening + 86400, 500);
    sales[3].status = BANK_SALE_ERROR;
    money_bank_bench_direct_reset();
    for (size_t position = 0; position < 5; position++) (void)money_bank_bench_direct_sale(&sales[position]);
}

static void t_counted_means_finished_and_a_charge(ctest_t *test) {
    bank_cardpay_sale sale = money_bank_bench_sale(1, NIGHT, 100);
    CHECK(test, money_bank_sale_counted(&sale));
    sale.type = MONEY_BANK_TYPE_CHARGE - 1;
    CHECK(test, !money_bank_sale_counted(&sale));
    sale.type = MONEY_BANK_TYPE_CHARGE;
    sale.status = BANK_SALE_PENDING;
    CHECK(test, !money_bank_sale_counted(&sale));
    CHECK(test, !money_bank_sale_counted(NULL));
}

static void t_status_names_cover_one_to_seven(ctest_t *test) {
    CHECK(test, name_is(BANK_SALE_FINISHED, "finished"));
    CHECK(test, name_is(BANK_SALE_ERROR, "error"));
    CHECK(test, name_is(BANK_SALE_PENDING, "pending"));
    CHECK(test, name_is(BANK_SALE_REFUNDED, "refunded"));
    CHECK(test, name_is(BANK_SALE_CANCELLED, "cancelled"));
    CHECK(test, name_is(BANK_SALE_DISPUTED, "disputed"));
    CHECK(test, name_is(BANK_SALE_OTHER, "other"));
    CHECK(test, name_is(0, ""));
    CHECK(test, name_is(BANK_SALE_OTHER + 1, ""));
}

static void t_nights_between_lists_held_nights_in_order(ctest_t *test) {
    const money_bank_night *out[8];
    money_bank_span span = {NIGHT + 1, NIGHT + 6};
    const money_bank_bank *state = money_bank_bench_direct();
    fold_nights();
    CHECK_EQ_U64(test, money_bank_nights_between(state, &span, out, 8), 3);
    CHECK_EQ_I64(test, out[0]->night, NIGHT + 2);
    CHECK_EQ_I64(test, out[2]->night, NIGHT + 6);
    span = (money_bank_span){NIGHT, NIGHT + 10};
    CHECK_EQ_U64(test, money_bank_nights_between(state, &span, out, 2), 2);
    CHECK_EQ_I64(test, out[1]->night, NIGHT + 2);
    span = (money_bank_span){NIGHT + 4, NIGHT + 4};
    CHECK_EQ_U64(test, money_bank_nights_between(state, &span, out, 8), 1);
    span = (money_bank_span){NIGHT + 6, NIGHT};
    CHECK_EQ_U64(test, money_bank_nights_between(state, &span, out, 8), 0);
}

static void t_nights_between_refuses_what_cannot_be_listed(ctest_t *test) {
    const money_bank_night *out[8];
    money_bank_span span = {NIGHT, NIGHT + 10};
    const money_bank_bank *state = money_bank_bench_direct();
    fold_nights();
    CHECK_EQ_U64(test, money_bank_nights_between(state, &span, out, 0), 0);
    CHECK_EQ_U64(test, money_bank_nights_between(state, &span, NULL, 8), 0);
    CHECK_EQ_U64(test, money_bank_nights_between(NULL, &span, out, 8), 0);
    CHECK_EQ_U64(test, money_bank_nights_between(state, NULL, out, 8), 0);
}

static void t_a_night_lookup_finds_held_nights_only(ctest_t *test) {
    fold_nights();
    CHECK(test, money_bank_night_of(money_bank_bench_direct(), NIGHT + 4) != NULL);
    CHECK(test, money_bank_night_of(money_bank_bench_direct(), NIGHT + 3) == NULL);
    CHECK(test, money_bank_night_of(NULL, NIGHT) == NULL);
}

static void t_a_night_is_final_once_the_mark_reaches_the_next_noon(ctest_t *test) {
    const money_bank_bank *state = money_bank_bench_direct();
    money_bank_bench_direct_reset();
    CHECK(test, money_bank_bench_direct_mark(money_bank_bench_start(NIGHT + 1) - 1));
    CHECK(test, !money_bank_night_final(state, NIGHT));
    CHECK(test, money_bank_night_final(state, NIGHT - 1));
    CHECK(test, money_bank_bench_direct_mark(money_bank_bench_start(NIGHT + 1)));
    CHECK(test, money_bank_night_final(state, NIGHT));
    CHECK(test, !money_bank_night_final(state, NIGHT + 1));
    CHECK(test, !money_bank_night_final(state, MONEY_BANK_NIGHT_MIN - 1));
    CHECK(test, !money_bank_night_final(state, MONEY_BANK_NIGHT_MAX + 1));
    CHECK(test, !money_bank_night_final(NULL, NIGHT));
}

static void t_stored_values_read_zero_without_a_slice(ctest_t *test) {
    const money_bank_bank *state = money_bank_bench_direct();
    money_bank_bench_direct_reset();
    CHECK(test, money_bank_bench_direct_mark(money_bank_bench_evening(NIGHT)));
    CHECK_EQ_I64(test, money_bank_taken_up_to(state), money_bank_bench_evening(NIGHT));
    CHECK_EQ_I64(test, money_bank_taken_up_to(NULL), 0);
    CHECK_EQ_I64(test, money_bank_newest_utc(NULL), 0);
    CHECK_EQ_I64(test, money_bank_frozen_up_to(NULL), 0);
    CHECK_EQ_I64(test, money_bank_frozen_up_to(state), 0);
    CHECK(test, !money_bank_nights_full(NULL));
    CHECK(test, !money_bank_nights_full(state));
    CHECK(test, !money_bank_night_needs_room(NULL, NIGHT));
}

static void t_a_sale_lookup_never_returns_a_free_slot(ctest_t *test) {
    bank_cardpay_sale sale = money_bank_bench_sale(3, NIGHT, 100);
    uint8_t zero[BANK_ID_BYTES] = {0};
    uint8_t unknown[BANK_ID_BYTES];
    const money_bank_bank *state = money_bank_bench_direct();
    money_bank_bench_direct_reset();
    money_bank_bench_id(unknown, 4);
    CHECK(test, money_bank_bench_direct_sale(&sale));
    CHECK(test, money_bank_sale_of(state, sale.sale_id) == &state->kept[0]);
    CHECK(test, money_bank_sale_of(state, zero) == NULL);
    CHECK(test, money_bank_sale_of(state, unknown) == NULL);
    CHECK(test, money_bank_sale_of(NULL, sale.sale_id) == NULL);
    CHECK(test, money_bank_sale_of(state, NULL) == NULL);
}

static void t_night_sales_are_ordered_by_time_then_id(ctest_t *test) {
    const bank_cardpay_sale *out[8];
    fold_burst();
    CHECK_EQ_U64(test, money_bank_night_sales(money_bank_bench_direct(), NIGHT, out, 8), 4);
    CHECK_EQ_I64(test, out[0]->amount_cents, 200);
    CHECK_EQ_I64(test, out[1]->amount_cents, 300);
    CHECK_EQ_I64(test, out[2]->amount_cents, 400);
    CHECK_EQ_I64(test, out[3]->amount_cents, 100);
    CHECK_EQ_U64(test, money_bank_night_sales(money_bank_bench_direct(), NIGHT + 1, out, 8), 1);
}

static void t_night_sales_keep_the_earliest_when_capped(ctest_t *test) {
    const bank_cardpay_sale *out[2];
    fold_burst();
    CHECK_EQ_U64(test, money_bank_night_sales(money_bank_bench_direct(), NIGHT, out, 2), 2);
    CHECK_EQ_I64(test, out[0]->amount_cents, 200);
    CHECK_EQ_I64(test, out[1]->amount_cents, 300);
    CHECK_EQ_U64(test, money_bank_night_sales(money_bank_bench_direct(), NIGHT, out, 0), 0);
    CHECK_EQ_U64(test, money_bank_night_sales(money_bank_bench_direct(), NIGHT, NULL, 2), 0);
    CHECK_EQ_U64(test, money_bank_night_sales(NULL, NIGHT, out, 2), 0);
    CHECK_EQ_U64(test, money_bank_night_sales(money_bank_bench_direct(), 0, out, 2), 0);
}

static void t_till_sales_list_only_counted_till_sales_and_count_them_all(ctest_t *test) {
    const bank_cardpay_sale *out[2];
    money_bank_sale_list list = {.out = out, .cap = 2, .found = 99};
    fold_burst();
    CHECK_EQ_U64(test, money_bank_till_sales(money_bank_bench_direct(), NIGHT, &list), 2);
    CHECK_EQ_U64(test, list.found, 3);
    CHECK_EQ_I64(test, out[0]->amount_cents, 200);
    CHECK_EQ_I64(test, out[1]->amount_cents, 300);
    list.cap = 0;
    CHECK_EQ_U64(test, money_bank_till_sales(money_bank_bench_direct(), NIGHT, &list), 0);
    CHECK_EQ_U64(test, list.found, 0);
    CHECK_EQ_U64(test, money_bank_till_sales(NULL, NIGHT, &list), 0);
    CHECK_EQ_U64(test, money_bank_till_sales(money_bank_bench_direct(), NIGHT, NULL), 0);
}

CTEST_SUITE("money_bank_sale_select",
    {"counted_means_finished_and_a_charge", t_counted_means_finished_and_a_charge},
    {"status_names_cover_one_to_seven", t_status_names_cover_one_to_seven},
    {"nights_between_lists_held_nights_in_order", t_nights_between_lists_held_nights_in_order},
    {"nights_between_refuses_what_cannot_be_listed", t_nights_between_refuses_what_cannot_be_listed},
    {"a_night_lookup_finds_held_nights_only", t_a_night_lookup_finds_held_nights_only},
    {"a_night_is_final_once_the_mark_reaches_the_next_noon", t_a_night_is_final_once_the_mark_reaches_the_next_noon},
    {"stored_values_read_zero_without_a_slice", t_stored_values_read_zero_without_a_slice},
    {"a_sale_lookup_never_returns_a_free_slot", t_a_sale_lookup_never_returns_a_free_slot},
    {"night_sales_are_ordered_by_time_then_id", t_night_sales_are_ordered_by_time_then_id},
    {"night_sales_keep_the_earliest_when_capped", t_night_sales_keep_the_earliest_when_capped},
    {"till_sales_list_only_counted_till_sales_and_count_them_all",
     t_till_sales_list_only_counted_till_sales_and_count_them_all})
