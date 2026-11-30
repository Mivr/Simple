#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/cardpay/tests/cpfx.h"

enum { NIGHT = CPFX_NIGHT };

static cardpay_slice_t g_cardpay;
static sales_slice_t g_sales;
static cardpay_match_t g_match;
static int64_t g_evening;

static void reset(void) {
    memset(&g_cardpay, 0, sizeof g_cardpay);
    memset(&g_sales, 0, sizeof g_sales);
    g_evening = cpfx_evening(NIGHT);
}

static void both_final(void) {
    cpfx_fold_mark(&g_cardpay, cpfx_start(NIGHT + 1));
    cpfx_fold_sales_mark(&g_sales, cpfx_start(NIGHT + 1));
}

static void viva(uint32_t number, int64_t offset_s, int32_t amount) {
    cardpay_sale_t sale = cpfx_sale_at(number, g_evening + offset_s, amount);
    cpfx_fold_sale(&g_cardpay, &sale);
}

static void fiscal(uint32_t receipt, int64_t offset_s, int32_t card) {
    sales_receipt_t made = cpfx_receipt(receipt, g_evening + offset_s, card);
    cpfx_fold_receipt(&g_sales, &made);
}

static bool match(void) {
    return cardpay_match_night(&g_cardpay, &g_sales, NIGHT, &g_match);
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
    CHECK_EQ_U64(test, g_match.viva_final + g_match.fiscal_final + g_match.viva_whole + g_match.fiscal_whole, 4);
    CHECK_EQ_U64(test, g_match.viva_sales, 3);
    CHECK_EQ_U64(test, g_match.fiscal_receipts, 3);
    CHECK_EQ_U64(test, g_match.matched_near, 3);
    CHECK_EQ_U64(test, g_match.matched_far, 0);
    CHECK_EQ_U64(test, g_match.viva_pair[1], 2);
    CHECK_EQ_U64(test, g_match.fiscal_pair[2], 3);
    CHECK_EQ_U64(test, g_match.viva_left + g_match.fiscal_left, 0);
    CHECK_EQ_I64(test, g_match.viva_cents, 5160);
    CHECK_EQ_I64(test, g_match.fiscal_card_cents, 5160);
    CHECK_EQ_I64(test, g_match.difference_cents, 0);
}

static void t_a_sale_pairs_the_receipt_nearest_in_time(ctest_t *test) {
    reset();
    viva(1, 0, 1000);
    fiscal(11, -300, 1000);
    fiscal(12, 100, 1000);
    CHECK(test, match());
    CHECK_EQ_U64(test, g_match.viva_pair[0], 2);
    CHECK_EQ_U64(test, g_match.fiscal_pair[0], 0);
    CHECK_EQ_U64(test, g_match.fiscal_left, 1);
    CHECK_EQ_I64(test, g_match.fiscal_left_cents, 1000);
}

static void t_a_tie_in_time_pairs_the_lower_index(ctest_t *test) {
    reset();
    viva(1, 0, 1000);
    fiscal(12, 100, 1000);
    fiscal(11, -100, 1000);
    CHECK(test, match());
    CHECK(test, g_match.fiscal[0] != NULL && g_match.fiscal[0]->receipt == 11);
    CHECK_EQ_U64(test, g_match.viva_pair[0], 1);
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
    CHECK_EQ_U64(test, g_match.matched_near, 1);
    CHECK_EQ_U64(test, g_match.matched_far, 2);
    CHECK_EQ_U64(test, g_match.viva_pair[1], 2);
    CHECK_EQ_U64(test, g_match.viva_pair[0], 1);
    CHECK_EQ_U64(test, g_match.viva_pair[2], 3);
    CHECK_EQ_U64(test, g_match.viva_pair[3], 0);
    CHECK_EQ_U64(test, g_match.viva_left, 1);
    CHECK_EQ_I64(test, g_match.viva_left_cents, 400);
    CHECK_EQ_U64(test, g_match.fiscal_left, 1);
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
    CHECK_EQ_U64(test, g_match.matched_near, 3);
    CHECK_EQ_U64(test, g_match.viva_pair[0], 1);
    CHECK_EQ_U64(test, g_match.viva_pair[1], 2);
    CHECK_EQ_U64(test, g_match.viva_pair[2], 3);
    CHECK(test, g_match.fiscal[0] != NULL && g_match.fiscal[0]->receipt == 12);
}

static void t_a_receipt_paid_by_two_cards_leaves_all_three_unpaired(ctest_t *test) {
    reset();
    viva(1, 0, 1800);
    viva(2, 30, 1200);
    fiscal(11, 60, 3000);
    CHECK(test, match());
    CHECK_EQ_U64(test, g_match.matched_near + g_match.matched_far, 0);
    CHECK_EQ_U64(test, g_match.viva_left, 2);
    CHECK_EQ_I64(test, g_match.viva_left_cents, 3000);
    CHECK_EQ_U64(test, g_match.fiscal_left, 1);
    CHECK_EQ_I64(test, g_match.fiscal_left_cents, 3000);
    CHECK_EQ_I64(test, g_match.difference_cents, 0);
}

static void add_refunds_and_others(void) {
    cardpay_sale_t refunded = cpfx_sale_at(2, g_evening + 10, 800);
    cardpay_sale_t online = cpfx_sale_at(3, g_evening + 20, 650);
    sales_receipt_t refund = cpfx_receipt(12, g_evening + 15, 800);
    refunded.status = CARDPAY_STATUS_REFUNDED;
    online.flags = 0;
    refund.kind = SALES_KIND_REFUND;
    cpfx_fold_sale(&g_cardpay, &refunded);
    cpfx_fold_sale(&g_cardpay, &online);
    cpfx_fold_receipt(&g_sales, &refund);
    fiscal(13, 25, 0);
}

static void t_refunds_cash_and_uncounted_sales_take_no_part_in_pairing(ctest_t *test) {
    reset();
    viva(1, 0, 900);
    fiscal(11, 5, 900);
    add_refunds_and_others();
    CHECK(test, match());
    CHECK_EQ_U64(test, g_match.viva_sales, 1);
    CHECK_EQ_U64(test, g_match.fiscal_receipts, 1);
    CHECK_EQ_U64(test, g_match.matched_near, 1);
    CHECK_EQ_U64(test, g_match.not_counted, 1);
    CHECK_EQ_I64(test, g_match.not_counted_cents, 800);
    CHECK_EQ_I64(test, g_match.viva_other_cents, 650);
    CHECK_EQ_I64(test, g_match.viva_cents, 900);
    CHECK_EQ_I64(test, g_match.fiscal_card_cents, 100);
    CHECK_EQ_I64(test, g_match.difference_cents, 800);
}

static void t_a_night_not_whole_on_either_side_gives_totals_without_pairs(ctest_t *test) {
    reset();
    viva(1, 0, 900);
    fiscal(11, 5, 900);
    g_cardpay.frozen_up_to_night = NIGHT;
    CHECK(test, match());
    CHECK_EQ_U64(test, g_match.viva_whole, 0);
    CHECK_EQ_U64(test, g_match.fiscal_whole, 1);
    CHECK_EQ_U64(test, g_match.viva_sales + g_match.fiscal_receipts + g_match.matched_near, 0);
    CHECK_EQ_I64(test, g_match.viva_cents, 900);
    g_cardpay.frozen_up_to_night = 0;
    g_sales.frozen_up_to_night = NIGHT;
    CHECK(test, match());
    CHECK_EQ_U64(test, g_match.viva_whole, 1);
    CHECK_EQ_U64(test, g_match.fiscal_whole, 0);
    CHECK_EQ_U64(test, g_match.viva_sales + g_match.fiscal_receipts + g_match.matched_near, 0);
    CHECK_EQ_I64(test, g_match.fiscal_card_cents, 900);
}

static void t_without_sales_there_are_no_receipts_and_bad_input_is_false(ctest_t *test) {
    reset();
    viva(1, 0, 900);
    CHECK(test, cardpay_match_night(&g_cardpay, NULL, NIGHT, &g_match));
    CHECK_EQ_U64(test, g_match.viva_sales, 1);
    CHECK_EQ_U64(test, g_match.fiscal_receipts, 0);
    CHECK_EQ_U64(test, g_match.viva_left, 1);
    CHECK_EQ_U64(test, g_match.fiscal_final, 0);
    CHECK(test, !cardpay_match_night(NULL, &g_sales, NIGHT, &g_match));
    CHECK_EQ_U64(test, g_match.viva_sales, 0);
    CHECK(test, !cardpay_match_night(&g_cardpay, &g_sales, NIGHT, NULL));
    CHECK(test, !cardpay_match_night(&g_cardpay, &g_sales, CARDPAY_NIGHT_MIN - 1, &g_match));
    CHECK(test, !cardpay_match_night(&g_cardpay, &g_sales, CARDPAY_NIGHT_MAX + 1, &g_match));
}

static void fill_viva(uint32_t count) {
    uint32_t number;
    for (number = 1; number <= count; number++) viva(number, (int64_t)number, 100);
}

static void fill_fiscal(uint32_t count) {
    uint32_t receipt;
    for (receipt = 1; receipt <= count; receipt++) fiscal(receipt, (int64_t)receipt, 100);
}

static void t_1024_on_each_side_is_whole_and_one_more_is_truncated(ctest_t *test) {
    reset();
    fill_viva(CARDPAY_NIGHT_SALES_MAX);
    fill_fiscal(CARDPAY_NIGHT_RECEIPTS_MAX);
    CHECK(test, match());
    CHECK_EQ_U64(test, g_match.truncated, 0);
    CHECK_EQ_U64(test, g_match.matched_near, CARDPAY_NIGHT_SALES_MAX);
    CHECK_EQ_U64(test, g_match.viva_pair[CARDPAY_NIGHT_SALES_MAX - 1], CARDPAY_NIGHT_RECEIPTS_MAX);
    viva(CARDPAY_NIGHT_SALES_MAX + 1u, CARDPAY_NIGHT_SALES_MAX + 1, 100);
    CHECK(test, match());
    CHECK_EQ_U64(test, g_match.truncated, 1);
    CHECK_EQ_U64(test, g_match.viva_sales, CARDPAY_NIGHT_SALES_MAX);
    CHECK_EQ_I64(test, g_match.viva_cents, 100 * (CARDPAY_NIGHT_SALES_MAX + 1));
}

static void t_more_than_1024_receipts_is_truncated(ctest_t *test) {
    reset();
    fill_fiscal(CARDPAY_NIGHT_RECEIPTS_MAX + 1u);
    CHECK(test, match());
    CHECK_EQ_U64(test, g_match.truncated, 1);
    CHECK_EQ_U64(test, g_match.fiscal_receipts, CARDPAY_NIGHT_RECEIPTS_MAX);
    CHECK_EQ_U64(test, g_match.fiscal_left, CARDPAY_NIGHT_RECEIPTS_MAX);
}

static int64_t gap_with(int32_t viva_cents, int32_t fiscal_cents, bool *raised) {
    int64_t gap = -1;
    reset();
    if (viva_cents != 0) viva(1, 0, viva_cents);
    if (fiscal_cents != 0) fiscal(11, 0, fiscal_cents);
    both_final();
    *raised = cardpay_gap(&g_cardpay, &g_sales, NIGHT, &gap);
    return gap;
}

static void t_a_gap_is_more_than_one_euro_of_viva_money_over_fiscal(ctest_t *test) {
    bool raised = true;
    CHECK_EQ_I64(test, gap_with(10100, 10000, &raised), 100);
    CHECK(test, !raised);
    CHECK_EQ_I64(test, gap_with(10101, 10000, &raised), 101);
    CHECK(test, raised);
    CHECK_EQ_I64(test, gap_with(5000, 10000, &raised), -5000);
    CHECK(test, !raised);
}

static void t_a_gap_needs_a_record_on_one_side(ctest_t *test) {
    bool raised = false;
    CHECK_EQ_I64(test, gap_with(500, 0, &raised), 500);
    CHECK(test, raised);
    CHECK_EQ_I64(test, gap_with(0, 0, &raised), 0);
    CHECK(test, !raised);
}

static void t_a_gap_needs_both_sides_final(ctest_t *test) {
    int64_t gap = -1;
    reset();
    viva(1, 0, 900);
    cpfx_fold_mark(&g_cardpay, cpfx_start(NIGHT + 1));
    CHECK(test, !cardpay_gap(&g_cardpay, &g_sales, NIGHT, &gap));
    CHECK_EQ_I64(test, gap, 0);
    reset();
    viva(1, 0, 900);
    cpfx_fold_sales_mark(&g_sales, cpfx_start(NIGHT + 1));
    CHECK(test, !cardpay_gap(&g_cardpay, &g_sales, NIGHT, &gap));
    CHECK(test, !cardpay_gap(NULL, &g_sales, NIGHT, &gap));
    CHECK(test, !cardpay_gap(&g_cardpay, NULL, NIGHT, &gap));
    CHECK(test, !cardpay_gap(&g_cardpay, &g_sales, NIGHT, NULL));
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
    {"more_than_1024_receipts_is_truncated", t_more_than_1024_receipts_is_truncated},
    {"a_gap_is_more_than_one_euro_of_viva_money_over_fiscal", t_a_gap_is_more_than_one_euro_of_viva_money_over_fiscal},
    {"a_gap_needs_a_record_on_one_side", t_a_gap_needs_a_record_on_one_side},
    {"a_gap_needs_both_sides_final", t_a_gap_needs_both_sides_final})
