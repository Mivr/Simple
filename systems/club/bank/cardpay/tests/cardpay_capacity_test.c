#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/cardpay/tests/cpfx.h"

enum { FIRST_NIGHT = CARDPAY_NIGHT_MIN, WINDOW_NIGHT = CPFX_NIGHT, SALES_A_NIGHT = 300 };

static cardpay_slice_t g_slice;
static ev_t g_out[2];

static void reset(void) {
    memset(&g_slice, 0, sizeof g_slice);
}

static void fold_one_sale_per_night(unsigned nights) {
    unsigned position;
    for (position = 0; position < nights; position++) {
        cardpay_sale_t sale = cpfx_sale(position + 1u, FIRST_NIGHT + (int32_t)position, 100);
        cpfx_fold_sale(&g_slice, &sale);
    }
}

static void t_the_last_free_night_is_taken_then_a_new_night_is_full(ctest_t *test) {
    cardpay_sale_t last = cpfx_sale(CARDPAY_NIGHTS_CAP, FIRST_NIGHT + CARDPAY_NIGHTS_CAP - 1, 100);
    cardpay_sale_t beyond = cpfx_sale(CARDPAY_NIGHTS_CAP + 1u, FIRST_NIGHT + CARDPAY_NIGHTS_CAP, 100);
    reset();
    fold_one_sale_per_night(CARDPAY_NIGHTS_CAP - 1u);
    CHECK(test, !cardpay_nights_full(&g_slice));
    CHECK_EQ_U64(test, cpfx_put_sale(&g_slice, &last, g_out), 1);
    CHECK_EQ_U64(test, g_out[0].h.type, CARDPAY_SALE_SET);
    CHECK(test, cardpay_nights_full(&g_slice));
    CHECK(test, cpfx_refused_with(cpfx_put_sale(&g_slice, &beyond, g_out), g_out, CARDPAY_REJECT_FULL));
    CHECK_EQ_I64(test, cpfx_rejected(&g_out[0]).night, FIRST_NIGHT + CARDPAY_NIGHTS_CAP);
    CHECK_EQ_U64(test, g_slice.n_nights, CARDPAY_NIGHTS_CAP);
    CHECK_EQ_U64(test, g_slice.n_rejected, 1);
}

static void t_a_full_table_still_takes_sales_of_held_nights(ctest_t *test) {
    cardpay_sale_t held = cpfx_sale(CARDPAY_NIGHTS_CAP + 5u, FIRST_NIGHT + 7, 250);
    reset();
    fold_one_sale_per_night(CARDPAY_NIGHTS_CAP);
    CHECK_EQ_U64(test, cpfx_put_sale(&g_slice, &held, g_out), 1);
    CHECK_EQ_U64(test, g_out[0].h.type, CARDPAY_SALE_SET);
    CHECK_EQ_I64(test, cardpay_night(&g_slice, FIRST_NIGHT + 7)->amount_cents, 350);
}

static void t_a_sale_set_for_a_new_night_when_full_only_counts_a_rejection(ctest_t *test) {
    cardpay_sale_t beyond = cpfx_sale(CARDPAY_NIGHTS_CAP + 1u, FIRST_NIGHT + CARDPAY_NIGHTS_CAP, 100);
    reset();
    fold_one_sale_per_night(CARDPAY_NIGHTS_CAP);
    cpfx_fold_sale(&g_slice, &beyond);
    CHECK_EQ_U64(test, g_slice.n_rejected, 1);
    CHECK_EQ_U64(test, g_slice.n_kept, CARDPAY_NIGHTS_CAP);
    CHECK(test, cardpay_sale(&g_slice, beyond.sale_id) == NULL);
}

static int32_t window_night_of(uint32_t number) {
    return WINDOW_NIGHT + (int32_t)((number - 1u) / SALES_A_NIGHT);
}

static void fill_the_window(void) {
    uint32_t number;
    reset();
    for (number = 1; number <= CARDPAY_KEPT_CAP; number++) {
        cardpay_sale_t sale = cpfx_sale(number, window_night_of(number), 100);
        cpfx_fold_sale(&g_slice, &sale);
    }
}

static void t_the_window_holds_8192_sales_without_freezing(ctest_t *test) {
    fill_the_window();
    CHECK_EQ_U64(test, g_slice.n_kept, CARDPAY_KEPT_CAP);
    CHECK_EQ_U64(test, g_slice.kept_next, 0);
    CHECK_EQ_I64(test, cardpay_frozen_up_to(&g_slice), 0);
    CHECK_EQ_U64(test, cardpay_night(&g_slice, WINDOW_NIGHT)->sales, SALES_A_NIGHT);
}

static void t_the_next_sale_evicts_the_oldest_and_freezes_its_night(ctest_t *test) {
    cardpay_sale_t newest = cpfx_sale(CARDPAY_KEPT_CAP + 1u, WINDOW_NIGHT + 40, 100);
    cardpay_sale_t first = cpfx_sale(1, WINDOW_NIGHT, 100);
    fill_the_window();
    CHECK_EQ_U64(test, cpfx_put_sale(&g_slice, &newest, g_out), 1);
    CHECK_EQ_U64(test, g_out[0].h.type, CARDPAY_SALE_SET);
    CHECK_EQ_U64(test, g_slice.n_kept, CARDPAY_KEPT_CAP);
    CHECK_EQ_U64(test, g_slice.kept_next, 1);
    CHECK_EQ_I64(test, cardpay_frozen_up_to(&g_slice), WINDOW_NIGHT);
    CHECK(test, cardpay_sale(&g_slice, first.sale_id) == NULL);
    CHECK_EQ_U64(test, cardpay_night(&g_slice, WINDOW_NIGHT)->sales, SALES_A_NIGHT);
    CHECK_EQ_I64(test, cardpay_night(&g_slice, WINDOW_NIGHT)->amount_cents, 100 * SALES_A_NIGHT);
}

static void t_a_correction_of_an_evicted_sale_is_too_old_and_counted_refused(ctest_t *test) {
    cardpay_sale_t newest = cpfx_sale(CARDPAY_KEPT_CAP + 1u, WINDOW_NIGHT + 40, 100);
    cardpay_sale_t first = cpfx_sale(1, WINDOW_NIGHT, 100);
    cardpay_rejected_t rejected;
    fill_the_window();
    CHECK_EQ_U64(test, cpfx_put_sale(&g_slice, &newest, g_out), 1);
    first.status = CARDPAY_STATUS_REFUNDED;
    CHECK(test, cpfx_refused_with(cpfx_put_sale(&g_slice, &first, g_out), g_out, CARDPAY_REJECT_TOO_OLD));
    rejected = cpfx_rejected(&g_out[0]);
    CHECK_EQ_MEM(test, rejected.sale, sizeof rejected.sale, first.sale_id, sizeof first.sale_id);
    CHECK_EQ_I64(test, rejected.night, WINDOW_NIGHT);
    CHECK_EQ_U64(test, cardpay_night(&g_slice, WINDOW_NIGHT)->refused, 1);
    CHECK_EQ_U64(test, cardpay_night(&g_slice, WINDOW_NIGHT)->sales, SALES_A_NIGHT);
    CHECK_EQ_U64(test, g_slice.n_rejected, 1);
}

static void t_a_kept_sale_of_a_frozen_night_still_takes_updates_in_its_slot(ctest_t *test) {
    cardpay_sale_t newest = cpfx_sale(CARDPAY_KEPT_CAP + 1u, WINDOW_NIGHT + 40, 100);
    cardpay_sale_t second = cpfx_sale(2, WINDOW_NIGHT, 100);
    cardpay_sale_t unseen = cpfx_sale(CARDPAY_KEPT_CAP + 2u, WINDOW_NIGHT, 100);
    fill_the_window();
    CHECK_EQ_U64(test, cpfx_put_sale(&g_slice, &newest, g_out), 1);
    second.status = CARDPAY_STATUS_REFUNDED;
    CHECK_EQ_U64(test, cpfx_put_sale(&g_slice, &second, g_out), 1);
    CHECK_EQ_U64(test, g_out[0].h.type, CARDPAY_SALE_SET);
    CHECK(test, cardpay_sale(&g_slice, second.sale_id) == &g_slice.kept[1]);
    CHECK_EQ_U64(test, cardpay_night(&g_slice, WINDOW_NIGHT)->sales, SALES_A_NIGHT - 1);
    CHECK(test, cpfx_refused_with(cpfx_put_sale(&g_slice, &unseen, g_out), g_out, CARDPAY_REJECT_TOO_OLD));
}

CTEST_SUITE("cardpay_capacity",
    {"the_last_free_night_is_taken_then_a_new_night_is_full",
     t_the_last_free_night_is_taken_then_a_new_night_is_full},
    {"a_full_table_still_takes_sales_of_held_nights", t_a_full_table_still_takes_sales_of_held_nights},
    {"a_sale_set_for_a_new_night_when_full_only_counts_a_rejection",
     t_a_sale_set_for_a_new_night_when_full_only_counts_a_rejection},
    {"the_window_holds_8192_sales_without_freezing", t_the_window_holds_8192_sales_without_freezing},
    {"the_next_sale_evicts_the_oldest_and_freezes_its_night", t_the_next_sale_evicts_the_oldest_and_freezes_its_night},
    {"a_correction_of_an_evicted_sale_is_too_old_and_counted_refused",
     t_a_correction_of_an_evicted_sale_is_too_old_and_counted_refused},
    {"a_kept_sale_of_a_frozen_night_still_takes_updates_in_its_slot",
     t_a_kept_sale_of_a_frozen_night_still_takes_updates_in_its_slot})
