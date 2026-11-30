#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/cardpay/tests/cpfx.h"

enum { NIGHT = CPFX_NIGHT };

static cardpay_slice_t g_slice;

static void reset(void) {
    memset(&g_slice, 0, sizeof g_slice);
}

static bool name_is(uint8_t status, const char *expected) {
    core_str_t name = cardpay_status_name(status);
    return name.len == strlen(expected) && (name.len == 0 || memcmp(name.ptr, expected, name.len) == 0);
}

static void t_counted_means_finished_and_a_charge(ctest_t *test) {
    cardpay_sale_t sale = cpfx_sale(1, NIGHT, 100);
    CHECK(test, cardpay_counted(&sale));
    sale.type = CARDPAY_TYPE_CHARGE - 1;
    CHECK(test, !cardpay_counted(&sale));
    sale.type = CARDPAY_TYPE_CHARGE;
    sale.status = CARDPAY_STATUS_PENDING;
    CHECK(test, !cardpay_counted(&sale));
    CHECK(test, !cardpay_counted(NULL));
}

static void t_status_names_cover_one_to_seven(ctest_t *test) {
    CHECK(test, name_is(CARDPAY_STATUS_FINISHED, "finished"));
    CHECK(test, name_is(CARDPAY_STATUS_ERROR, "error"));
    CHECK(test, name_is(CARDPAY_STATUS_PENDING, "pending"));
    CHECK(test, name_is(CARDPAY_STATUS_REFUNDED, "refunded"));
    CHECK(test, name_is(CARDPAY_STATUS_CANCELLED, "cancelled"));
    CHECK(test, name_is(CARDPAY_STATUS_DISPUTED, "disputed"));
    CHECK(test, name_is(CARDPAY_STATUS_OTHER, "other"));
    CHECK(test, name_is(0, ""));
    CHECK(test, name_is(CARDPAY_STATUS_OTHER + 1, ""));
}

static void fold_nights(void) {
    cardpay_sale_t sale;
    uint32_t number;
    for (number = 0; number < 6; number++) {
        sale = cpfx_sale(number + 1u, NIGHT + (int32_t)(2u * number), 100);
        cpfx_fold_sale(&g_slice, &sale);
    }
}

static void t_nights_between_lists_held_nights_in_order(ctest_t *test) {
    const cardpay_night_t *out[8];
    reset();
    fold_nights();
    CHECK_EQ_U64(test, cardpay_nights_between(&g_slice, NIGHT + 1, NIGHT + 6, out, 8), 3);
    CHECK_EQ_I64(test, out[0]->night, NIGHT + 2);
    CHECK_EQ_I64(test, out[2]->night, NIGHT + 6);
    CHECK_EQ_U64(test, cardpay_nights_between(&g_slice, NIGHT, NIGHT + 10, out, 2), 2);
    CHECK_EQ_I64(test, out[1]->night, NIGHT + 2);
    CHECK_EQ_U64(test, cardpay_nights_between(&g_slice, NIGHT + 4, NIGHT + 4, out, 8), 1);
    CHECK_EQ_U64(test, cardpay_nights_between(&g_slice, NIGHT + 6, NIGHT, out, 8), 0);
    CHECK_EQ_U64(test, cardpay_nights_between(&g_slice, NIGHT, NIGHT + 10, out, 0), 0);
    CHECK_EQ_U64(test, cardpay_nights_between(&g_slice, NIGHT, NIGHT + 10, NULL, 8), 0);
    CHECK_EQ_U64(test, cardpay_nights_between(NULL, NIGHT, NIGHT + 10, out, 8), 0);
}

static void t_a_night_lookup_finds_held_nights_only(ctest_t *test) {
    reset();
    fold_nights();
    CHECK(test, cardpay_night(&g_slice, NIGHT + 4) != NULL);
    CHECK(test, cardpay_night(&g_slice, NIGHT + 3) == NULL);
    CHECK(test, cardpay_night(NULL, NIGHT) == NULL);
}

static void t_a_night_is_final_once_the_mark_reaches_the_next_noon(ctest_t *test) {
    reset();
    cpfx_fold_mark(&g_slice, cpfx_start(NIGHT + 1) - 1);
    CHECK(test, !cardpay_night_final(&g_slice, NIGHT));
    CHECK(test, cardpay_night_final(&g_slice, NIGHT - 1));
    cpfx_fold_mark(&g_slice, cpfx_start(NIGHT + 1));
    CHECK(test, cardpay_night_final(&g_slice, NIGHT));
    CHECK(test, !cardpay_night_final(&g_slice, NIGHT + 1));
    CHECK(test, !cardpay_night_final(&g_slice, CARDPAY_NIGHT_MIN - 1));
    CHECK(test, !cardpay_night_final(&g_slice, CARDPAY_NIGHT_MAX + 1));
    CHECK(test, !cardpay_night_final(NULL, NIGHT));
}

static void t_stored_values_read_zero_without_a_slice(ctest_t *test) {
    reset();
    cpfx_fold_mark(&g_slice, cpfx_evening(NIGHT));
    CHECK_EQ_I64(test, cardpay_taken_up_to(&g_slice), cpfx_evening(NIGHT));
    CHECK_EQ_I64(test, cardpay_taken_up_to(NULL), 0);
    CHECK_EQ_I64(test, cardpay_newest_utc(NULL), 0);
    CHECK_EQ_I64(test, cardpay_frozen_up_to(NULL), 0);
    CHECK_EQ_I64(test, cardpay_frozen_up_to(&g_slice), 0);
    CHECK(test, !cardpay_nights_full(NULL));
    CHECK(test, !cardpay_nights_full(&g_slice));
}

static void t_a_sale_lookup_never_returns_a_free_slot(ctest_t *test) {
    cardpay_sale_t sale = cpfx_sale(3, NIGHT, 100);
    uint8_t zero[CLUB_ID_BYTES] = {0}, unknown[CLUB_ID_BYTES];
    reset();
    cpfx_id(unknown, 4);
    cpfx_fold_sale(&g_slice, &sale);
    CHECK(test, cardpay_sale(&g_slice, sale.sale_id) == &g_slice.kept[0]);
    CHECK(test, cardpay_sale(&g_slice, zero) == NULL);
    CHECK(test, cardpay_sale(&g_slice, unknown) == NULL);
    CHECK(test, cardpay_sale(NULL, sale.sale_id) == NULL);
    CHECK(test, cardpay_sale(&g_slice, NULL) == NULL);
}

static void fold_burst(void) {
    int64_t evening = cpfx_evening(NIGHT);
    cardpay_sale_t sales[5];
    size_t position;
    sales[0] = cpfx_sale_at(9, evening + 30, 100);
    sales[1] = cpfx_sale_at(4, evening + 10, 200);
    sales[2] = cpfx_sale_at(7, evening + 10, 300);
    sales[3] = cpfx_sale_at(2, evening + 20, 400);
    sales[4] = cpfx_sale_at(5, evening + 86400, 500);
    sales[3].status = CARDPAY_STATUS_ERROR;
    for (position = 0; position < 5; position++) cpfx_fold_sale(&g_slice, &sales[position]);
}

static void t_night_sales_are_ordered_by_time_then_id(ctest_t *test) {
    const cardpay_sale_t *out[8];
    reset();
    fold_burst();
    CHECK_EQ_U64(test, cardpay_night_sales(&g_slice, NIGHT, out, 8), 4);
    CHECK_EQ_I64(test, out[0]->amount_cents, 200);
    CHECK_EQ_I64(test, out[1]->amount_cents, 300);
    CHECK_EQ_I64(test, out[2]->amount_cents, 400);
    CHECK_EQ_I64(test, out[3]->amount_cents, 100);
    CHECK_EQ_U64(test, cardpay_night_sales(&g_slice, NIGHT + 1, out, 8), 1);
}

static void t_night_sales_keep_the_earliest_when_capped(ctest_t *test) {
    const cardpay_sale_t *out[2];
    reset();
    fold_burst();
    CHECK_EQ_U64(test, cardpay_night_sales(&g_slice, NIGHT, out, 2), 2);
    CHECK_EQ_I64(test, out[0]->amount_cents, 200);
    CHECK_EQ_I64(test, out[1]->amount_cents, 300);
    CHECK_EQ_U64(test, cardpay_night_sales(&g_slice, NIGHT, out, 0), 0);
    CHECK_EQ_U64(test, cardpay_night_sales(&g_slice, NIGHT, NULL, 2), 0);
    CHECK_EQ_U64(test, cardpay_night_sales(NULL, NIGHT, out, 2), 0);
    CHECK_EQ_U64(test, cardpay_night_sales(&g_slice, 0, out, 2), 0);
}

CTEST_SUITE("cardpay_select",
    {"counted_means_finished_and_a_charge", t_counted_means_finished_and_a_charge},
    {"status_names_cover_one_to_seven", t_status_names_cover_one_to_seven},
    {"nights_between_lists_held_nights_in_order", t_nights_between_lists_held_nights_in_order},
    {"a_night_lookup_finds_held_nights_only", t_a_night_lookup_finds_held_nights_only},
    {"a_night_is_final_once_the_mark_reaches_the_next_noon", t_a_night_is_final_once_the_mark_reaches_the_next_noon},
    {"stored_values_read_zero_without_a_slice", t_stored_values_read_zero_without_a_slice},
    {"a_sale_lookup_never_returns_a_free_slot", t_a_sale_lookup_never_returns_a_free_slot},
    {"night_sales_are_ordered_by_time_then_id", t_night_sales_are_ordered_by_time_then_id},
    {"night_sales_keep_the_earliest_when_capped", t_night_sales_keep_the_earliest_when_capped})
