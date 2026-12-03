#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_bank/tests/money_bank_bench.h"

enum { NIGHT = MONEY_BANK_BENCH_NIGHT };

static money_bank_bank copy;

static bank_cardpay_sale till_sale(uint32_t number, int32_t amount, int32_t tip, int32_t commission) {
    bank_cardpay_sale sale = money_bank_bench_sale(number, NIGHT, amount);
    sale.tip_cents = tip;
    sale.commission_cents = commission;
    return sale;
}

static void t_a_counted_till_sale_adds_to_its_night(ctest_t *test) {
    bank_cardpay_sale sale = till_sale(1, 4250, 250, 38);
    const money_bank_night *night;
    money_bank_bench_direct_reset();
    CHECK(test, money_bank_bench_direct_sale(&sale));
    night = money_bank_night_of(money_bank_bench_direct(), NIGHT);
    CHECK(test, night != NULL);
    if (night == NULL) return;
    CHECK_EQ_U64(test, night->sales, 1);
    CHECK_EQ_I64(test, night->amount_cents, 4250);
    CHECK_EQ_I64(test, night->tip_cents, 250);
    CHECK_EQ_I64(test, night->commission_cents, 38);
    CHECK_EQ_U64(test, night->other_sales + night->not_counted, 0);
    CHECK_EQ_U64(test, money_bank_bench_direct()->n_kept, 1);
    CHECK_EQ_U64(test, money_bank_bench_direct()->kept_next, 1);
    CHECK_EQ_I64(test, money_bank_newest_utc(money_bank_bench_direct()), sale.ins_utc);
    CHECK_EQ_MEM(test, money_bank_sale_of(money_bank_bench_direct(), sale.sale_id), sizeof sale, &sale, sizeof sale);
}

static void t_a_sale_without_the_till_flag_counts_as_another_source(ctest_t *test) {
    bank_cardpay_sale sale = till_sale(1, 3000, 0, 27);
    const money_bank_night *night;
    money_bank_bench_direct_reset();
    sale.flags = BANK_SALE_HAS_PARENT;
    CHECK(test, money_bank_bench_direct_sale(&sale));
    night = money_bank_night_of(money_bank_bench_direct(), NIGHT);
    CHECK(test, night != NULL);
    if (night == NULL) return;
    CHECK_EQ_U64(test, night->sales, 0);
    CHECK_EQ_U64(test, night->other_sales, 1);
    CHECK_EQ_I64(test, night->other_cents, 3000);
    CHECK_EQ_I64(test, night->commission_cents, 27);
    CHECK_EQ_I64(test, night->amount_cents, 0);
}

static void t_a_sale_not_finished_or_not_a_charge_is_not_counted(ctest_t *test) {
    bank_cardpay_sale pending = till_sale(1, 1500, 0, 0);
    bank_cardpay_sale other_type = till_sale(2, -700, 0, 0);
    const money_bank_night *night;
    money_bank_bench_direct_reset();
    pending.status = BANK_SALE_PENDING;
    other_type.type = 7;
    CHECK(test, money_bank_bench_direct_sale(&pending));
    CHECK(test, money_bank_bench_direct_sale(&other_type));
    night = money_bank_night_of(money_bank_bench_direct(), NIGHT);
    CHECK(test, night != NULL);
    if (night == NULL) return;
    CHECK_EQ_U64(test, night->not_counted, 2);
    CHECK_EQ_I64(test, night->not_counted_cents, 800);
    CHECK_EQ_U64(test, night->sales + night->other_sales, 0);
}

static void t_a_refunded_sale_moves_from_counted_to_not_counted(ctest_t *test) {
    bank_cardpay_sale sale = till_sale(1, 4250, 250, 38);
    const money_bank_night *night;
    money_bank_bench_direct_reset();
    CHECK(test, money_bank_bench_direct_sale(&sale));
    sale.status = BANK_SALE_REFUNDED;
    CHECK(test, money_bank_bench_direct_sale(&sale));
    night = money_bank_night_of(money_bank_bench_direct(), NIGHT);
    CHECK(test, night != NULL);
    if (night == NULL) return;
    CHECK_EQ_U64(test, night->sales, 0);
    CHECK_EQ_I64(test, night->amount_cents + night->tip_cents + night->commission_cents, 0);
    CHECK_EQ_U64(test, night->not_counted, 1);
    CHECK_EQ_I64(test, night->not_counted_cents, 4250);
    CHECK_EQ_U64(test, money_bank_bench_direct()->n_kept, 1);
    CHECK_EQ_U64(test, money_bank_sale_of(money_bank_bench_direct(), sale.sale_id)->status, BANK_SALE_REFUNDED);
}

static void t_a_sale_set_applied_twice_equals_once(ctest_t *test) {
    bank_cardpay_sale sale = till_sale(1, 4250, 250, 38);
    money_bank_bench_direct_reset();
    CHECK(test, money_bank_bench_direct_sale(&sale));
    copy = *money_bank_bench_direct();
    CHECK(test, money_bank_bench_direct_sale(&sale));
    CHECK_EQ_MEM(test, money_bank_bench_direct(), sizeof copy, &copy, sizeof copy);
}

static void t_a_sale_moved_to_another_night_leaves_the_old_night_empty(ctest_t *test) {
    bank_cardpay_sale sale = till_sale(1, 4250, 0, 0);
    const money_bank_night *old_night;
    const money_bank_night *new_night;
    money_bank_bench_direct_reset();
    CHECK(test, money_bank_bench_direct_sale(&sale));
    sale = money_bank_bench_sale(1, NIGHT + 1, 4250);
    CHECK(test, money_bank_bench_direct_sale(&sale));
    old_night = money_bank_night_of(money_bank_bench_direct(), NIGHT);
    new_night = money_bank_night_of(money_bank_bench_direct(), NIGHT + 1);
    CHECK(test, old_night != NULL && new_night != NULL);
    if (old_night == NULL || new_night == NULL) return;
    CHECK_EQ_U64(test, old_night->sales, 0);
    CHECK_EQ_I64(test, old_night->amount_cents, 0);
    CHECK_EQ_U64(test, new_night->sales, 1);
    CHECK_EQ_U64(test, money_bank_bench_direct()->n_kept, 1);
}

static void t_nights_are_created_in_ascending_order(ctest_t *test) {
    bank_cardpay_sale later = money_bank_bench_sale(1, NIGHT + 5, 100);
    bank_cardpay_sale earlier = money_bank_bench_sale(2, NIGHT, 100);
    bank_cardpay_sale middle = money_bank_bench_sale(3, NIGHT + 2, 100);
    const money_bank_bank *state = money_bank_bench_direct();
    money_bank_bench_direct_reset();
    CHECK(test, money_bank_bench_direct_sale(&later));
    CHECK(test, money_bank_bench_direct_sale(&earlier));
    CHECK(test, money_bank_bench_direct_sale(&middle));
    CHECK_EQ_U64(test, state->n_nights, 3);
    CHECK_EQ_I64(test, state->night[0].night, NIGHT);
    CHECK_EQ_I64(test, state->night[1].night, NIGHT + 2);
    CHECK_EQ_I64(test, state->night[2].night, NIGHT + 5);
    CHECK_EQ_I64(test, money_bank_newest_utc(state), later.ins_utc);
}

static void t_the_mark_keeps_its_maximum(ctest_t *test) {
    int64_t evening = money_bank_bench_evening(NIGHT);
    money_bank_bench_direct_reset();
    CHECK(test, money_bank_bench_direct_mark(evening));
    CHECK(test, money_bank_bench_direct_mark(evening - 100));
    CHECK_EQ_I64(test, money_bank_taken_up_to(money_bank_bench_direct()), evening);
    CHECK(test, money_bank_bench_direct_mark(evening + 5));
    CHECK_EQ_I64(test, money_bank_taken_up_to(money_bank_bench_direct()), evening + 5);
    CHECK_EQ_U64(test, money_bank_bench_direct()->n_rejected, 0);
}

static void t_a_malformed_fact_only_counts_a_rejection(ctest_t *test) {
    bank_cardpay_sale sale = till_sale(1, 4250, 0, 0);
    const money_bank_bank *state = money_bank_bench_direct();
    money_bank_bench_direct_reset();
    sale.reserved = 1;
    CHECK(test, money_bank_bench_direct_sale(&sale));
    sale = till_sale(2, 4250, 0, 0);
    sale.night = NIGHT + 1;
    CHECK(test, money_bank_bench_direct_sale(&sale));
    CHECK(test, money_bank_bench_direct_mark(-5));
    CHECK_EQ_U64(test, state->n_rejected, 3);
    CHECK_EQ_U64(test, state->n_nights, 0);
    CHECK_EQ_U64(test, state->n_kept, 0);
    CHECK_EQ_I64(test, state->taken_up_to_utc, 0);
}

static void t_a_mark_at_the_end_of_the_range_is_taken_and_one_past_is_counted(ctest_t *test) {
    int64_t last = money_bank_bench_start(MONEY_BANK_NIGHT_MAX + 1) - 1;
    const money_bank_bank *state = money_bank_bench_direct();
    money_bank_bench_direct_reset();
    CHECK(test, money_bank_bench_direct_mark(last + 1));
    CHECK(test, money_bank_bench_direct_mark(0));
    CHECK_EQ_U64(test, state->n_rejected, 2);
    CHECK_EQ_I64(test, state->taken_up_to_utc, 0);
    CHECK(test, money_bank_bench_direct_mark(last));
    CHECK_EQ_I64(test, state->taken_up_to_utc, last);
    CHECK(test, !money_bank_night_final(state, MONEY_BANK_NIGHT_MAX));
}

static void t_a_sale_outside_the_rules_of_the_reactor_only_counts(ctest_t *test) {
    bank_cardpay_sale bad[6];
    const money_bank_bank *state = money_bank_bench_direct();
    money_bank_bench_direct_reset();
    for (int index = 0; index < 6; index++) bad[index] = till_sale(1, 4250, 250, 38);
    bad[0].status = 0;
    bad[1].flags = 4;
    bad[2].amount_cents = MONEY_BANK_SALE_MAX_CENTS + 1;
    bad[3].tip_cents = 4251;
    bad[4].commission_cents = -1;
    bad[5].ins_utc = money_bank_bench_start(NIGHT + 1) + 1;
    for (int index = 0; index < 6; index++) CHECK(test, money_bank_bench_direct_sale(&bad[index]));
    CHECK_EQ_U64(test, state->n_rejected, 6);
    CHECK_EQ_U64(test, state->n_nights, 0);
}

static bank_cardpay_rejected rejection(int32_t night, uint8_t reason) {
    bank_cardpay_rejected rejected = {.night = night, .command = BANK_CARDPAY_COMMAND_PUT_SALE, .reason = reason};
    money_bank_bench_id(rejected.sale, 5);
    return rejected;
}

static void t_rejections_count_and_too_old_counts_refused_on_a_held_night(ctest_t *test) {
    bank_cardpay_sale sale = till_sale(1, 4250, 0, 0);
    bank_cardpay_rejected bad_night = rejection(NIGHT, BANK_CARDPAY_REJECT_BAD_NIGHT);
    bank_cardpay_rejected too_old = rejection(NIGHT, BANK_CARDPAY_REJECT_TOO_OLD);
    bank_cardpay_rejected elsewhere = rejection(NIGHT - 40, BANK_CARDPAY_REJECT_TOO_OLD);
    const money_bank_bank *state = money_bank_bench_direct();
    money_bank_bench_direct_reset();
    CHECK(test, money_bank_bench_direct_sale(&sale));
    CHECK(test, money_bank_bench_direct_fold(BANK_CARDPAY_REJECTED, &bad_night, sizeof bad_night));
    CHECK(test, money_bank_bench_direct_fold(BANK_CARDPAY_REJECTED, &too_old, sizeof too_old));
    CHECK(test, money_bank_bench_direct_fold(BANK_CARDPAY_REJECTED, &elsewhere, sizeof elsewhere));
    CHECK_EQ_U64(test, state->n_rejected, 3);
    CHECK_EQ_U64(test, money_bank_night_of(state, NIGHT)->refused, 1);
    CHECK(test, money_bank_night_of(state, NIGHT - 40) == NULL);
}

CTEST_SUITE("money_bank_sale_fold",
    {"a_counted_till_sale_adds_to_its_night", t_a_counted_till_sale_adds_to_its_night},
    {"a_sale_without_the_till_flag_counts_as_another_source", t_a_sale_without_the_till_flag_counts_as_another_source},
    {"a_sale_not_finished_or_not_a_charge_is_not_counted", t_a_sale_not_finished_or_not_a_charge_is_not_counted},
    {"a_refunded_sale_moves_from_counted_to_not_counted", t_a_refunded_sale_moves_from_counted_to_not_counted},
    {"a_sale_set_applied_twice_equals_once", t_a_sale_set_applied_twice_equals_once},
    {"a_sale_moved_to_another_night_leaves_the_old_night_empty",
     t_a_sale_moved_to_another_night_leaves_the_old_night_empty},
    {"nights_are_created_in_ascending_order", t_nights_are_created_in_ascending_order},
    {"the_mark_keeps_its_maximum", t_the_mark_keeps_its_maximum},
    {"a_malformed_fact_only_counts_a_rejection", t_a_malformed_fact_only_counts_a_rejection},
    {"a_mark_at_the_end_of_the_range_is_taken_and_one_past_is_counted",
     t_a_mark_at_the_end_of_the_range_is_taken_and_one_past_is_counted},
    {"a_sale_outside_the_rules_of_the_reactor_only_counts", t_a_sale_outside_the_rules_of_the_reactor_only_counts},
    {"rejections_count_and_too_old_counts_refused_on_a_held_night",
     t_rejections_count_and_too_old_counts_refused_on_a_held_night})
