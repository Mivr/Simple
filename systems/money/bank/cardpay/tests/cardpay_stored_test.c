#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/cardpay/tests/cardpay_direct.h"

enum { NIGHT = BENCH_NIGHT };

static money_bank_bank image;
static cardpay_match match_out;

static void preset_with(void (*change)(money_bank_bank *)) {
    memset(&image, 0, sizeof image);
    change(&image);
}

static void count_past_the_array(money_bank_bank *state) {
    state->n_nights = UINT32_MAX;
}

static void frozen_at_the_top(money_bank_bank *state) {
    state->frozen_up_to_night = INT32_MAX;
}

static void frozen_at_the_bottom(money_bank_bank *state) {
    state->frozen_up_to_night = INT32_MIN;
}

static void t_put_sale_on_a_stored_count_past_the_limit_is_refused_full(ctest_t *test) {
    bank_cardpay_sale sale = cardpay_bench_sale(1, NIGHT, 900);
    CHECK(test, cardpay_bench_open());
    preset_with(count_past_the_array);
    CHECK(test, cardpay_bench_preset(&image));
    CHECK(test, cardpay_bench_refused_with(cardpay_bench_put_sale(&sale), BANK_CARDPAY_REJECT_FULL));
}

static void t_a_stored_frozen_night_at_either_end_decides_too_old_as_given(ctest_t *test) {
    bank_cardpay_sale sale = cardpay_bench_sale(1, NIGHT, 900);
    CHECK(test, cardpay_bench_open());
    preset_with(frozen_at_the_top);
    CHECK(test, cardpay_bench_preset(&image));
    CHECK(test, cardpay_bench_refused_with(cardpay_bench_put_sale(&sale), BANK_CARDPAY_REJECT_TOO_OLD));
    preset_with(frozen_at_the_bottom);
    CHECK(test, cardpay_bench_preset(&image));
    CHECK_EQ_U64(test, cardpay_bench_put_sale(&sale), 1);
    CHECK_EQ_U64(test, cardpay_bench_kind(0), BANK_CARDPAY_SALE_SET);
}

static void t_a_stored_kept_sale_of_extreme_fields_is_replaced_by_a_valid_put(ctest_t *test) {
    bank_cardpay_sale sale = cardpay_bench_sale(1, NIGHT, 900);
    CHECK(test, cardpay_bench_open());
    memset(&image, 0, sizeof image);
    image.kept[MONEY_BANK_KEPT_CAP - 1u] = sale;
    image.kept[MONEY_BANK_KEPT_CAP - 1u].ins_utc = INT64_MAX;
    image.kept[MONEY_BANK_KEPT_CAP - 1u].night = INT32_MIN;
    image.kept[MONEY_BANK_KEPT_CAP - 1u].amount_cents = INT32_MIN;
    image.frozen_up_to_night = INT32_MAX;
    CHECK(test, cardpay_bench_preset(&image));
    CHECK_EQ_U64(test, cardpay_bench_put_sale(&sale), 1);
    CHECK_EQ_U64(test, cardpay_bench_kind(0), BANK_CARDPAY_SALE_SET);
}

static void stored_nights(int64_t viva_cents, int64_t fiscal_cents) {
    direct_reset();
    direct_bank()->n_nights = 1;
    direct_bank()->night[0].night = NIGHT;
    direct_bank()->night[0].amount_cents = viva_cents;
    direct_bank()->taken_up_to_utc = INT64_MAX;
    direct_sales()->n_nights = 1;
    direct_sales()->nights[0].night = NIGHT;
    direct_sales()->nights[0].card_cents = fiscal_cents;
    direct_sales()->taken_up_to_utc = INT64_MAX;
}

static void t_difference_on_a_stored_amount_past_the_limit_saturates(ctest_t *test) {
    stored_nights(INT64_MAX, INT64_MIN);
    CHECK(test, cardpay_match_night(direct_bank(), direct_sales(), NIGHT, &match_out));
    CHECK_EQ_I64(test, match_out.difference_cents, INT64_MAX);
    stored_nights(INT64_MIN, INT64_MAX);
    CHECK(test, cardpay_match_night(direct_bank(), direct_sales(), NIGHT, &match_out));
    CHECK_EQ_I64(test, match_out.difference_cents, INT64_MIN);
    stored_nights(INT64_MIN, 1);
    CHECK(test, cardpay_match_night(direct_bank(), direct_sales(), NIGHT, &match_out));
    CHECK_EQ_I64(test, match_out.difference_cents, INT64_MIN);
    stored_nights(INT64_MAX - 1, -1);
    CHECK(test, cardpay_match_night(direct_bank(), direct_sales(), NIGHT, &match_out));
    CHECK_EQ_I64(test, match_out.difference_cents, INT64_MAX);
}

static void t_gap_on_a_stored_amount_past_the_limit_saturates(ctest_t *test) {
    int64_t gap = 0;
    stored_nights(INT64_MAX, INT64_MIN);
    CHECK(test, cardpay_gap(direct_bank(), direct_sales(), NIGHT, &gap));
    CHECK_EQ_I64(test, gap, INT64_MAX);
    stored_nights(INT64_MIN, INT64_MAX);
    CHECK(test, !cardpay_gap(direct_bank(), direct_sales(), NIGHT, &gap));
    CHECK_EQ_I64(test, gap, INT64_MIN);
    stored_nights(0, 0);
    CHECK(test, !cardpay_gap(direct_bank(), direct_sales(), NIGHT, &gap));
    CHECK_EQ_I64(test, gap, 0);
}

static void stored_pair_at_the_extremes(int64_t ins_utc, int64_t complete_utc) {
    bank_cardpay_sale sale = cardpay_bench_sale(1, NIGHT, 500);
    money_sales_shared_kept *kept = &direct_sales()->kept[0];
    stored_nights(0, 0);
    sale.ins_utc = ins_utc;
    direct_bank()->kept[0] = sale;
    kept->receipt = 7;
    kept->night = NIGHT;
    kept->complete_utc = complete_utc;
    kept->card_cents = 500;
    kept->status = MONEY_RECEIPT_COMPLETE;
    kept->kind = MONEY_RECEIPT_SALE;
}

static void t_pairing_stored_times_at_the_extremes_never_overflows(ctest_t *test) {
    stored_pair_at_the_extremes(INT64_MAX, INT64_MIN);
    CHECK(test, cardpay_match_night(direct_bank(), direct_sales(), NIGHT, &match_out));
    CHECK_EQ_U64(test, match_out.viva_sales, 1);
    CHECK_EQ_U64(test, match_out.fiscal_receipts, 1);
    CHECK_EQ_U64(test, match_out.matched_near + match_out.matched_far, 0);
    stored_pair_at_the_extremes(INT64_MIN, INT64_MAX);
    CHECK(test, cardpay_match_night(direct_bank(), direct_sales(), NIGHT, &match_out));
    CHECK_EQ_U64(test, match_out.matched_near + match_out.matched_far, 0);
    stored_pair_at_the_extremes(INT64_MAX, INT64_MAX - CARDPAY_MATCH_FAR_S);
    CHECK(test, cardpay_match_night(direct_bank(), direct_sales(), NIGHT, &match_out));
    CHECK_EQ_U64(test, match_out.matched_far, 1);
}

static void t_stored_receipt_counts_past_their_limits_mark_the_list_truncated(ctest_t *test) {
    stored_nights(0, 0);
    direct_sales()->nights[0].receipts = UINT32_MAX;
    direct_sales()->nights[0].refunds = UINT32_MAX;
    CHECK(test, cardpay_match_night(direct_bank(), direct_sales(), NIGHT, &match_out));
    CHECK_EQ_U64(test, match_out.truncated, 1);
    CHECK_EQ_U64(test, match_out.fiscal_receipts, 0);
}

static void t_stored_left_amounts_at_the_limits_sum_without_overflow(ctest_t *test) {
    stored_nights(0, 0);
    for (uint32_t index = 0; index < CARDPAY_NIGHT_SALES_MAX; index++) {
        bank_cardpay_sale sale = cardpay_bench_sale(index + 1u, NIGHT, INT32_MIN);
        direct_bank()->kept[index] = sale;
    }
    CHECK(test, cardpay_match_night(direct_bank(), direct_sales(), NIGHT, &match_out));
    CHECK_EQ_U64(test, match_out.viva_left, CARDPAY_NIGHT_SALES_MAX);
    CHECK_EQ_I64(test, match_out.viva_left_cents, (int64_t)INT32_MIN * CARDPAY_NIGHT_SALES_MAX);
}

CTEST_SUITE("cardpay_stored",
    {"put_sale_on_a_stored_count_past_the_limit_is_refused_full",
     t_put_sale_on_a_stored_count_past_the_limit_is_refused_full},
    {"a_stored_frozen_night_at_either_end_decides_too_old_as_given",
     t_a_stored_frozen_night_at_either_end_decides_too_old_as_given},
    {"a_stored_kept_sale_of_extreme_fields_is_replaced_by_a_valid_put",
     t_a_stored_kept_sale_of_extreme_fields_is_replaced_by_a_valid_put},
    {"difference_on_a_stored_amount_past_the_limit_saturates", t_difference_on_a_stored_amount_past_the_limit_saturates},
    {"gap_on_a_stored_amount_past_the_limit_saturates", t_gap_on_a_stored_amount_past_the_limit_saturates},
    {"pairing_stored_times_at_the_extremes_never_overflows", t_pairing_stored_times_at_the_extremes_never_overflows},
    {"stored_receipt_counts_past_their_limits_mark_the_list_truncated",
     t_stored_receipt_counts_past_their_limits_mark_the_list_truncated},
    {"stored_left_amounts_at_the_limits_sum_without_overflow", t_stored_left_amounts_at_the_limits_sum_without_overflow})
