#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/cardpay/tests/cardpay_direct.h"

enum { NIGHT = BENCH_NIGHT };

static cardpay_match match_out;
static int64_t evening;

static void reset(void) {
    direct_reset();
    evening = bench_evening(NIGHT);
}

static void viva(uint32_t number, int64_t offset_s, int32_t amount) {
    bank_cardpay_sale sale = bench_sale_at(number, evening + offset_s, amount);
    (void)direct_sale(&sale);
}

static void fiscal(uint32_t receipt, int64_t offset_s, int32_t card) {
    money_sales_receipt made = direct_receipt(receipt, evening + offset_s, card);
    (void)direct_put_receipt(&made);
}

static bool match(void) {
    return cardpay_match_night(direct_bank(), direct_sales(), NIGHT, &match_out);
}

static void both_final(void) {
    (void)cardpay_direct_mark(cardpay_bench_start(NIGHT + 1));
    (void)direct_sales_mark(cardpay_bench_start(NIGHT + 1));
}

static void t_exact_pairs_pair_one_to_one_in_round_one(ctest_t *test) {
    reset();
    viva(1, 0, 1200);
    viva(2, 60, 3400);
    viva(3, 120, 560);
    fiscal(11, 30, 1200);
    fiscal(12, 90, 3400);
    fiscal(13, 150, 560);
    both_final();
    CHECK(test, match());
    CHECK_EQ_U64(test, match_out.viva_final + match_out.fiscal_final + match_out.viva_whole + match_out.fiscal_whole, 4);
    CHECK_EQ_U64(test, match_out.viva_sales, 3);
    CHECK_EQ_U64(test, match_out.fiscal_receipts, 3);
    CHECK_EQ_U64(test, match_out.matched_near, 3);
    CHECK_EQ_U64(test, match_out.matched_far, 0);
    CHECK_EQ_U64(test, match_out.viva_pair[1], 2);
    CHECK_EQ_U64(test, match_out.fiscal_pair[2], 3);
    CHECK_EQ_U64(test, match_out.viva_left + match_out.fiscal_left, 0);
    CHECK_EQ_I64(test, match_out.viva_cents, 5160);
    CHECK_EQ_I64(test, match_out.fiscal_card_cents, 5160);
    CHECK_EQ_I64(test, match_out.difference_cents, 0);
}

static void t_a_sale_pairs_the_receipt_nearest_in_time(ctest_t *test) {
    reset();
    viva(1, 0, 1000);
    fiscal(11, -300, 1000);
    fiscal(12, 100, 1000);
    CHECK(test, match());
    CHECK_EQ_U64(test, match_out.viva_pair[0], 2);
    CHECK_EQ_U64(test, match_out.fiscal_pair[0], 0);
    CHECK_EQ_U64(test, match_out.fiscal_left, 1);
    CHECK_EQ_I64(test, match_out.fiscal_left_cents, 1000);
}

static void t_a_tie_in_time_pairs_the_lower_index(ctest_t *test) {
    reset();
    viva(1, 0, 1000);
    fiscal(12, 100, 1000);
    fiscal(11, -100, 1000);
    CHECK(test, match());
    CHECK(test, match_out.fiscal[0] != NULL && match_out.fiscal[0]->receipt == 11);
    CHECK_EQ_U64(test, match_out.viva_pair[0], 1);
}

static void t_round_two_pairs_within_an_hour_after_round_one(ctest_t *test) {
    reset();
    viva(1, 0, 700);
    viva(2, 650, 700);
    viva(3, 2000, 900);
    viva(4, 2001, 400);
    fiscal(11, 700, 700);
    fiscal(12, 2000 + CARDPAY_MATCH_FAR_S, 900);
    fiscal(13, 2001 + CARDPAY_MATCH_FAR_S + 1, 400);
    fiscal(14, -2500, 700);
    CHECK(test, match());
    CHECK_EQ_U64(test, match_out.matched_near, 1);
    CHECK_EQ_U64(test, match_out.matched_far, 2);
    CHECK_EQ_U64(test, match_out.viva_pair[1], 2);
    CHECK_EQ_U64(test, match_out.viva_pair[0], 1);
    CHECK_EQ_U64(test, match_out.viva_pair[2], 3);
    CHECK_EQ_U64(test, match_out.viva_pair[3], 0);
    CHECK_EQ_U64(test, match_out.viva_left, 1);
    CHECK_EQ_I64(test, match_out.viva_left_cents, 400);
    CHECK_EQ_U64(test, match_out.fiscal_left, 1);
}

static void t_equal_amounts_in_a_burst_pair_in_time_order(ctest_t *test) {
    reset();
    viva(1, 0, 500);
    viva(2, 20, 500);
    viva(3, 40, 500);
    fiscal(11, 45, 500);
    fiscal(12, 5, 500);
    fiscal(13, 25, 500);
    CHECK(test, match());
    CHECK_EQ_U64(test, match_out.matched_near, 3);
    CHECK_EQ_U64(test, match_out.viva_pair[0], 1);
    CHECK_EQ_U64(test, match_out.viva_pair[1], 2);
    CHECK_EQ_U64(test, match_out.viva_pair[2], 3);
    CHECK(test, match_out.fiscal[0] != NULL && match_out.fiscal[0]->receipt == 12);
}

static void t_a_receipt_paid_by_two_cards_leaves_all_three_unpaired(ctest_t *test) {
    reset();
    viva(1, 0, 1800);
    viva(2, 30, 1200);
    fiscal(11, 60, 3000);
    CHECK(test, match());
    CHECK_EQ_U64(test, match_out.matched_near + match_out.matched_far, 0);
    CHECK_EQ_U64(test, match_out.viva_left, 2);
    CHECK_EQ_I64(test, match_out.viva_left_cents, 3000);
    CHECK_EQ_U64(test, match_out.fiscal_left, 1);
    CHECK_EQ_I64(test, match_out.fiscal_left_cents, 3000);
    CHECK_EQ_I64(test, match_out.difference_cents, 0);
}

static void add_refunds_and_others(void) {
    bank_cardpay_sale refunded = bench_sale_at(2, evening + 10, 800);
    bank_cardpay_sale online = bench_sale_at(3, evening + 20, 650);
    money_sales_receipt refund = direct_receipt(12, evening + 15, 800);
    refunded.status = BANK_SALE_REFUNDED;
    online.flags = 0;
    refund.kind = MONEY_RECEIPT_REFUND;
    (void)direct_sale(&refunded);
    (void)direct_sale(&online);
    (void)direct_put_receipt(&refund);
    fiscal(13, 25, 0);
}

static void t_refunds_cash_and_uncounted_sales_take_no_part_in_pairing(ctest_t *test) {
    reset();
    viva(1, 0, 900);
    fiscal(11, 5, 900);
    add_refunds_and_others();
    CHECK(test, match());
    CHECK_EQ_U64(test, match_out.viva_sales, 1);
    CHECK_EQ_U64(test, match_out.fiscal_receipts, 1);
    CHECK_EQ_U64(test, match_out.matched_near, 1);
    CHECK_EQ_U64(test, match_out.not_counted, 1);
    CHECK_EQ_I64(test, match_out.not_counted_cents, 800);
    CHECK_EQ_I64(test, match_out.viva_other_cents, 650);
    CHECK_EQ_I64(test, match_out.viva_cents, 900);
    CHECK_EQ_I64(test, match_out.fiscal_card_cents, 100);
    CHECK_EQ_I64(test, match_out.difference_cents, 800);
}

static void t_a_night_not_whole_on_either_side_gives_totals_without_pairs(ctest_t *test) {
    reset();
    viva(1, 0, 900);
    fiscal(11, 5, 900);
    direct_bank()->frozen_up_to_night = NIGHT;
    CHECK(test, match());
    CHECK_EQ_U64(test, match_out.viva_whole, 0);
    CHECK_EQ_U64(test, match_out.fiscal_whole, 1);
    CHECK_EQ_U64(test, match_out.viva_sales + match_out.fiscal_receipts + match_out.matched_near, 0);
    CHECK_EQ_I64(test, match_out.viva_cents, 900);
    direct_bank()->frozen_up_to_night = 0;
    direct_sales()->frozen_up_to_night = NIGHT;
    CHECK(test, match());
    CHECK_EQ_U64(test, match_out.viva_whole, 1);
    CHECK_EQ_U64(test, match_out.fiscal_whole, 0);
    CHECK_EQ_U64(test, match_out.viva_sales + match_out.fiscal_receipts + match_out.matched_near, 0);
    CHECK_EQ_I64(test, match_out.fiscal_card_cents, 900);
}

static void t_without_sales_there_are_no_receipts_and_bad_input_is_false(ctest_t *test) {
    reset();
    viva(1, 0, 900);
    CHECK(test, cardpay_match_night(direct_bank(), NULL, NIGHT, &match_out));
    CHECK_EQ_U64(test, match_out.viva_sales, 1);
    CHECK_EQ_U64(test, match_out.fiscal_receipts, 0);
    CHECK_EQ_U64(test, match_out.viva_left, 1);
    CHECK_EQ_U64(test, match_out.fiscal_final, 0);
    CHECK(test, !cardpay_match_night(NULL, direct_sales(), NIGHT, &match_out));
    CHECK_EQ_U64(test, match_out.viva_sales, 0);
    CHECK(test, !cardpay_match_night(direct_bank(), direct_sales(), NIGHT, NULL));
    CHECK(test, !cardpay_match_night(direct_bank(), direct_sales(), BANK_DAY_MIN - 1, &match_out));
    CHECK(test, !cardpay_match_night(direct_bank(), direct_sales(), BANK_DAY_MAX + 1, &match_out));
}

static void fill_viva(uint32_t count) {
    for (uint32_t number = 1; number <= count; number++) viva(number, (int64_t)number, 100);
}

static void fill_fiscal(uint32_t count) {
    for (uint32_t receipt = 1; receipt <= count; receipt++) fiscal(receipt, (int64_t)receipt, 100);
}

static void t_1024_on_each_side_is_whole_and_one_more_is_truncated(ctest_t *test) {
    reset();
    fill_viva(CARDPAY_NIGHT_SALES_MAX);
    fill_fiscal(CARDPAY_NIGHT_RECEIPTS_MAX);
    CHECK(test, match());
    CHECK_EQ_U64(test, match_out.truncated, 0);
    CHECK_EQ_U64(test, match_out.matched_near, CARDPAY_NIGHT_SALES_MAX);
    CHECK_EQ_U64(test, match_out.viva_pair[CARDPAY_NIGHT_SALES_MAX - 1], CARDPAY_NIGHT_RECEIPTS_MAX);
    viva(CARDPAY_NIGHT_SALES_MAX + 1u, CARDPAY_NIGHT_SALES_MAX + 1, 100);
    CHECK(test, match());
    CHECK_EQ_U64(test, match_out.truncated, 1);
    CHECK_EQ_U64(test, match_out.viva_sales, CARDPAY_NIGHT_SALES_MAX);
    CHECK_EQ_I64(test, match_out.viva_cents, 100 * (CARDPAY_NIGHT_SALES_MAX + 1));
}

static void t_more_than_1024_receipts_is_truncated(ctest_t *test) {
    reset();
    fill_fiscal(CARDPAY_NIGHT_RECEIPTS_MAX + 1u);
    CHECK(test, match());
    CHECK_EQ_U64(test, match_out.truncated, 1);
    CHECK_EQ_U64(test, match_out.fiscal_receipts, CARDPAY_NIGHT_RECEIPTS_MAX);
    CHECK_EQ_U64(test, match_out.fiscal_left, CARDPAY_NIGHT_RECEIPTS_MAX);
}

CTEST_SUITE("cardpay_match",
    {"exact_pairs_pair_one_to_one_in_round_one", t_exact_pairs_pair_one_to_one_in_round_one},
    {"a_sale_pairs_the_receipt_nearest_in_time", t_a_sale_pairs_the_receipt_nearest_in_time},
    {"a_tie_in_time_pairs_the_lower_index", t_a_tie_in_time_pairs_the_lower_index},
    {"round_two_pairs_within_an_hour_after_round_one", t_round_two_pairs_within_an_hour_after_round_one},
    {"equal_amounts_in_a_burst_pair_in_time_order", t_equal_amounts_in_a_burst_pair_in_time_order},
    {"a_receipt_paid_by_two_cards_leaves_all_three_unpaired", t_a_receipt_paid_by_two_cards_leaves_all_three_unpaired},
    {"refunds_cash_and_uncounted_sales_take_no_part_in_pairing",
     t_refunds_cash_and_uncounted_sales_take_no_part_in_pairing},
    {"a_night_not_whole_on_either_side_gives_totals_without_pairs",
     t_a_night_not_whole_on_either_side_gives_totals_without_pairs},
    {"without_sales_there_are_no_receipts_and_bad_input_is_false",
     t_without_sales_there_are_no_receipts_and_bad_input_is_false},
    {"1024_on_each_side_is_whole_and_one_more_is_truncated", t_1024_on_each_side_is_whole_and_one_more_is_truncated},
    {"more_than_1024_receipts_is_truncated", t_more_than_1024_receipts_is_truncated})
