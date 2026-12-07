#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/cardpay/tests/cardpay_direct.h"

enum { NIGHT = BENCH_NIGHT };

static money_bank_bank kept_bank;
static cardpay_match match_out;

static void t_the_module_handles_two_inputs_and_reads_money_bank(ctest_t *test) {
    CHECK(test, strcmp(cardpay_module.name, "bank.cardpay") == 0);
    CHECK_EQ_U64(test, cardpay_module.handler_count, 2);
    CHECK_EQ_U64(test, cardpay_module.handlers[0].kind, BANK_CARDPAY_PUT_SALE);
    CHECK_EQ_U64(test, cardpay_module.handlers[1].kind, BANK_CARDPAY_PUT_TAKEN_UP_TO);
    CHECK_EQ_U64(test, cardpay_module.read_count, 1);
    CHECK(test, strcmp(cardpay_module.reads[0].selector, "money.bank") == 0);
    CHECK_EQ_U64(test, cardpay_module.reads[0].bytes, sizeof(money_bank_bank));
    CHECK_EQ_U64(test, cardpay_module.selector_count, 0);
    CHECK_EQ_U64(test, cardpay_module.state_bytes, 0);
}

static void t_match_layout_is_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(cardpay_match, viva_sales), 8);
    CHECK_EQ_U64(test, offsetof(cardpay_match, truncated), 36);
    CHECK_EQ_U64(test, offsetof(cardpay_match, viva_cents), 40);
    CHECK_EQ_U64(test, offsetof(cardpay_match, viva_pair), 112);
    CHECK_EQ_U64(test, offsetof(cardpay_match, viva), 112 + 4 * CARDPAY_NIGHT_SALES_MAX);
    CHECK_EQ_U64(test, sizeof(cardpay_match), CARDPAY_MATCH_BYTES);
}

static void t_constants_are_the_contract_values(ctest_t *test) {
    CHECK_EQ_U64(test, CARDPAY_NIGHT_SALES_MAX, 1024);
    CHECK_EQ_U64(test, CARDPAY_NIGHT_RECEIPTS_MAX, 1024);
    CHECK_EQ_U64(test, CARDPAY_TAKEN_STEP_S, 600);
    CHECK_EQ_U64(test, CARDPAY_MATCH_NEAR_S, 600);
    CHECK_EQ_U64(test, CARDPAY_MATCH_FAR_S, 3600);
    CHECK_EQ_U64(test, CARDPAY_GAP_MIN_CENTS, 100);
    CHECK_EQ_U64(test, MONEY_BANK_UTC_OFFSET_S, 7200);
}

static void t_the_module_opens_in_the_bench_beside_money_bank(ctest_t *test) {
    uint32_t bytes = 0;
    CHECK(test, cardpay_bench_open());
    CHECK(test, evtest_state(&cardpay_bench_kit()->bench, "money.bank", &bytes) == cardpay_bench_bank());
    CHECK_EQ_U64(test, bytes, sizeof(money_bank_bank));
}

static unsigned put_sale(uint32_t number, int64_t offset_s, int32_t amount) {
    bank_cardpay_sale sale = bench_sale_at(number, bench_evening(NIGHT) + offset_s, amount);
    return cardpay_bench_put_sale(&sale);
}

static unsigned put_bad(void) {
    bank_cardpay_sale bad = cardpay_bench_sale(9, NIGHT, 100);
    bad.flags = 4;
    return cardpay_bench_put_sale(&bad);
}

static void t_inputs_through_steps_give_one_fact_each_or_none(ctest_t *test) {
    CHECK(test, cardpay_bench_open());
    CHECK_EQ_U64(test, put_sale(1, 0, 2500), 1);
    CHECK_EQ_U64(test, put_sale(1, 0, 2500), 0);
    CHECK_EQ_U64(test, put_bad(), 1);
    CHECK_EQ_U64(test, cardpay_bench_kind(0), BANK_CARDPAY_REJECTED);
    CHECK_EQ_U64(test, bench_put_mark(cardpay_bench_start(NIGHT + 1)), 1);
    CHECK_EQ_U64(test, money_bank_night_of(cardpay_bench_bank(), NIGHT)->sales, 1);
    CHECK_EQ_U64(test, cardpay_bench_bank()->n_rejected, 1);
    CHECK(test, money_bank_night_final(cardpay_bench_bank(), NIGHT));
}

static unsigned run_a_night(void) {
    money_sales_receipt first = direct_receipt(41, bench_evening(NIGHT) + 20, 2500);
    money_sales_receipt second = direct_receipt(42, bench_evening(NIGHT) + 400, 1600);
    unsigned facts = put_sale(1, 0, 2500) + put_sale(2, 300, 1800) + put_sale(1, 0, 2500) + put_bad();
    direct_reset();
    facts += direct_put_receipt(&first) && direct_put_receipt(&second) ? 2u : 0u;
    facts += direct_sales_mark(cardpay_bench_start(NIGHT + 1)) ? 1u : 0u;
    return facts + bench_put_mark(cardpay_bench_start(NIGHT + 1));
}

static void t_the_night_compares_across_the_two_selectors(ctest_t *test) {
    int64_t gap = 0;
    CHECK(test, cardpay_bench_open());
    CHECK_EQ_U64(test, run_a_night(), 7);
    CHECK(test, cardpay_match_night(cardpay_bench_bank(), direct_sales(), NIGHT, &match_out));
    CHECK_EQ_U64(test, match_out.viva_final + match_out.fiscal_final, 2);
    CHECK_EQ_U64(test, match_out.matched_near, 1);
    CHECK_EQ_U64(test, match_out.viva_left, 1);
    CHECK_EQ_U64(test, match_out.fiscal_left, 1);
    CHECK_EQ_I64(test, match_out.difference_cents, 200);
    CHECK(test, cardpay_gap(cardpay_bench_bank(), direct_sales(), NIGHT, &gap));
    CHECK_EQ_I64(test, gap, 200);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    CHECK(test, cardpay_bench_open());
    CHECK_EQ_U64(test, run_a_night(), 7);
    CHECK(test, cardpay_bench_refold_same());
}

static void t_a_refused_step_leaves_the_bank_as_it_was(ctest_t *test) {
    bank_cardpay_sale sale = cardpay_bench_sale(1, NIGHT, 900);
    CHECK(test, cardpay_bench_open());
    CHECK(test, bench_seed_mark(bench_evening(NIGHT)));
    memcpy(&kept_bank, cardpay_bench_bank(), sizeof kept_bank);
    cardpay_bench_refusing(true);
    CHECK_EQ_U64(test, cardpay_bench_put_sale(&sale), BENCH_STEP_FAILED);
    CHECK_EQ_U64(test, evtest_kit_refusal(cardpay_bench_kit()).reason, EV_REFUSED_UNDECLARED_EMIT);
    CHECK(test, memcmp(&kept_bank, cardpay_bench_bank(), sizeof kept_bank) == 0);
    cardpay_bench_refusing(false);
    CHECK_EQ_U64(test, cardpay_bench_put_sale(&sale), 1);
    CHECK_EQ_U64(test, cardpay_bench_kind(0), BANK_CARDPAY_SALE_SET);
    CHECK_EQ_U64(test, money_bank_night_of(cardpay_bench_bank(), NIGHT)->sales, 1);
}

static void t_a_step_of_unknown_time_is_handled_as_any_other(ctest_t *test) {
    bank_cardpay_sale sale = cardpay_bench_sale(1, NIGHT, 900);
    CHECK(test, cardpay_bench_open());
    cardpay_bench_set_time(INT64_MIN);
    CHECK_EQ_U64(test, cardpay_bench_put_sale(&sale), 1);
    CHECK_EQ_U64(test, cardpay_bench_kind(0), BANK_CARDPAY_SALE_SET);
    CHECK_EQ_I64(test, cardpay_bench_time(0), INT64_MIN);
    CHECK_EQ_U64(test, bench_put_mark(cardpay_bench_start(NIGHT + 1)), 1);
}

static void t_a_step_older_than_the_last_is_handled(ctest_t *test) {
    bank_cardpay_sale first = cardpay_bench_sale(1, NIGHT, 900);
    bank_cardpay_sale second = cardpay_bench_sale(2, NIGHT, 400);
    CHECK(test, cardpay_bench_open());
    cardpay_bench_set_time((int64_t)(BENCH_NOW + 3600) * BENCH_MICROSECONDS);
    CHECK_EQ_U64(test, cardpay_bench_put_sale(&first), 1);
    cardpay_bench_set_time((int64_t)BENCH_NOW * BENCH_MICROSECONDS);
    CHECK_EQ_U64(test, cardpay_bench_put_sale(&second), 1);
    CHECK_EQ_I64(test, money_bank_night_of(cardpay_bench_bank(), NIGHT)->amount_cents, 1300);
}

CTEST_SUITE("cardpay_module",
    {"the_module_handles_two_inputs_and_reads_money_bank", t_the_module_handles_two_inputs_and_reads_money_bank},
    {"match_layout_is_fixed", t_match_layout_is_fixed},
    {"constants_are_the_contract_values", t_constants_are_the_contract_values},
    {"the_module_opens_in_the_bench_beside_money_bank", t_the_module_opens_in_the_bench_beside_money_bank},
    {"inputs_through_steps_give_one_fact_each_or_none", t_inputs_through_steps_give_one_fact_each_or_none},
    {"the_night_compares_across_the_two_selectors", t_the_night_compares_across_the_two_selectors},
    {"refold_gives_the_same_state", t_refold_gives_the_same_state},
    {"a_refused_step_leaves_the_bank_as_it_was", t_a_refused_step_leaves_the_bank_as_it_was},
    {"a_step_of_unknown_time_is_handled_as_any_other", t_a_step_of_unknown_time_is_handled_as_any_other},
    {"a_step_older_than_the_last_is_handled", t_a_step_older_than_the_last_is_handled})
