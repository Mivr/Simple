#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_money/tests/outside_money_bench.h"

static outside_money_money kept;
static outside_money_money before;

static bool prelude(unsigned count) {
    if (!outside_money_bench_open()) return false;
    for (unsigned index = 0; index < count; index++) {
        if (!outside_money_bench_fold_sample(index)) return false;
    }
    return true;
}

static evtest_rc refused_step(unsigned index) {
    outside_money_bench_sample sample;
    outside_money_bench_sample_of(index, &sample);
    outside_money_bench_refusing(true);
    return outside_money_bench_step(sample.kind, sample.bytes, sample.length);
}

static void check_copied(ctest_t *test, unsigned index) {
    CHECK(test, prelude(index));
    before = *outside_money_bench_state();
    CHECK_EQ_I64(test, refused_step(index), EVTEST_REFUSED);
    kept = *outside_money_bench_state();
    CHECK(test, memcmp(&before, &kept, sizeof kept) != 0);
    CHECK(test, prelude(index + 1u));
    CHECK_EQ_MEM(test, outside_money_bench_state(), sizeof kept, &kept, sizeof kept);
}

static void t_a_refused_step_still_copies_the_fact(ctest_t *test) {
    for (unsigned index = 0; index < BENCH_FACT_COUNT; index++) check_copied(test, index);
}

static void t_a_refused_step_copies_every_pos_fact(ctest_t *test) {
    for (unsigned index = 0; index < 12u; index++) {
        outside_money_bench_sample sample;
        outside_money_bench_sample_of(index, &sample);
        CHECK(test, sample.kind >= OUTSIDE_FOREIGN_POS_GROUP_SET && sample.kind <= OUTSIDE_FOREIGN_POS_CATEGORY_DROPPED);
        check_copied(test, index);
    }
}

static void t_a_refused_receipt_and_sales_mark_are_still_copied(ctest_t *test) {
    check_copied(test, 12);
    check_copied(test, 13);
    CHECK_EQ_I64(test, outside_money_sales_taken_up_to(outside_money_bench_state()), BENCH_NOW);
}

static void t_a_refused_card_sale_and_card_mark_are_still_copied(ctest_t *test) {
    check_copied(test, 14);
    CHECK_EQ_I64(test, outside_money_card_newest_utc(outside_money_bench_state()), BENCH_NOW);
    check_copied(test, 15);
}

static void t_a_refused_balance_and_txn_are_still_copied(ctest_t *test) {
    check_copied(test, 16);
    CHECK(test, outside_money_wallet_primary(outside_money_bench_state(), BENCH_EUR) != NULL);
    check_copied(test, 17);
}

static void t_a_refused_item_fact_is_still_copied(ctest_t *test) {
    check_copied(test, BENCH_FIRST_ITEM);
    CHECK_EQ_U64(test, outside_money_bench_state()->pos.items[0].pos_id, 60);
    check_copied(test, BENCH_FIRST_ITEM + 1u);
    CHECK_EQ_U64(test, outside_money_next_waiting(outside_money_bench_state(), 0), 0);
    check_copied(test, BENCH_FIRST_ITEM + 2u);
    CHECK_EQ_U64(test, outside_money_bench_state()->pos.items[0].key, 0);
}

static void t_without_the_refusal_the_step_is_accepted(ctest_t *test) {
    outside_money_bench_sample sample;
    CHECK(test, outside_money_bench_open());
    outside_money_bench_sample_of(0, &sample);
    CHECK_EQ_I64(test, outside_money_bench_step(sample.kind, sample.bytes, sample.length), EVTEST_OK);
}

CTEST_SUITE("outside_money_refused",
    {"a_refused_step_still_copies_the_fact", t_a_refused_step_still_copies_the_fact},
    {"a_refused_step_copies_every_pos_fact", t_a_refused_step_copies_every_pos_fact},
    {"a_refused_receipt_and_sales_mark_are_still_copied", t_a_refused_receipt_and_sales_mark_are_still_copied},
    {"a_refused_card_sale_and_card_mark_are_still_copied", t_a_refused_card_sale_and_card_mark_are_still_copied},
    {"a_refused_balance_and_txn_are_still_copied", t_a_refused_balance_and_txn_are_still_copied},
    {"a_refused_item_fact_is_still_copied", t_a_refused_item_fact_is_still_copied},
    {"without_the_refusal_the_step_is_accepted", t_without_the_refusal_the_step_is_accepted})
